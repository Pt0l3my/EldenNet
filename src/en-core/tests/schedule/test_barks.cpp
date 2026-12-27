// The bark scheduler on a simulated clock (barks.hpp, serving.hpp; NPC §9.4–§9.6, §9.11): a line from event to view
// to BarkShown and its K NpcSaid; the draw-time deadline and the core's own grace; the input epoch; the quiet after a
// conversation; pool-only triggers silent; serving's ring, speaker sets and the squad's last line; the death gloat;
// a card's own live line (live_lines.hpp; NPC §9.9): its call and prompt, its gates, silence and refusals, who answers;
// a fighter's line as the fight goes (fight_lines.hpp; O262): one call a moment, a written line where none comes;
// and NPC §9.11's busy fight line for line, both cases, with its checks set in the test (a world Augur cannot stage
// before S7: NPC pairs and a persona ally). Every character is invented; the lines are the shipped cards' seeds.
#include <doctest.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/augur/golden.hpp"
#include "en/augur/words.hpp"
#include "en/core/barks.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/fight_lines.hpp"
#include "en/core/pool_path.hpp"
#include "en/core/speech_sanitizer.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

augur::ActorRef card_ref(std::uint64_t h, std::uint32_t card) {
  return augur::ActorRef{augur::ActorRef::Kind::Card, proto::ChrHandle{h}, card, 0};
}

struct Fight {
  Identity id = loaded(shipped_with());
  Triggers triggers = *Triggers::from(pack_of(shipped_with()).others);
  Predicates predicates;
  Directory personas;
  Behaviour behaviour;
  ChecksRecord checks;
  BarkContext ctx;
  Barks barks;
  std::vector<BarkActor> actors;
  Mono now = 0;
  std::uint64_t epoch = 0;
  bool conversation_open = false;
  std::optional<Mono> quiet_until;
  bool native_talk = false;
  bool ack = true;  // the stand-in surface acknowledges each new view on the next step
  std::vector<BarkNote> notes;
  std::vector<Refused> refused;  // of the last step alone
  std::vector<augur::Event> said;
  std::vector<proto::BarkView> views;
  std::vector<std::uint32_t> to_ack;
  std::uint64_t steps = 0;
  OwnHost host;  // a persona's stage, when a case sets it
  Heard heard;           // NPC §9.8: the lines of earlier steps, as the core keeps them
  bool hearing = false;  // a case that lets the lines shown be heard
  LiveIn live;           // a card's own live line (NPC §9.9), where a case lets a call go
  std::optional<proto::LlmEvent> answer;  // the event of the next step
  std::vector<proto::LlmRequest> asked;
  std::vector<proto::RequestId> cancelled;
  std::vector<CallNote> calls;
  std::vector<std::uint32_t> live_ids;  // live lines asked for, not on view yet

  Fight() {
    // A persona ally with combat seeds of its own, built by hand (the persona files' combat seeds are slice 8's).
    ContentPack pack;
    Persona p;
    p.id = "blaidd_test";
    p.hash = "0badc0de";
    p.display_name_fallback = "Ally";
    p.stages.push_back(PersonaStage{});
    p.stages.back().id = "base";
    p.stages.back().when = "true";
    p.record = nlohmann::json{{"seed",
                               {{"engaged", {"On them, together.", "Stay close and strike.", "Here they come."}},
                                {"struck_hard", {"Hah, that stung.", "A good blow, and my last gift.", "Hold fast."}},
                                {"foe_fell", {"One down.", "That one is done.", "Next."}}}}};
    pack.personas.push_back(std::move(p));
    personas = Directory::build(std::move(pack), Realm::Eval, predicates);
    barks.set_content(&triggers, &personas);
    ctx.behaviour = &behaviour;
    ctx.types = &id.types();
    ctx.checks = &checks;
    ctx.realm = Realm::Eval;
    ctx.limits = triggers.limits();
  }
  static Verification ci() { return Verification{true, true}; }

  BarkActor& card(std::uint64_t h, std::string_view card_id, std::array<float, 3> pos, augur::SquadId squad) {
    BarkActor a;
    a.handle = proto::ChrHandle{h};
    const auto idx = static_cast<std::uint32_t>(*id.cards().index(card_id));
    a.ref = card_ref(h, idx);
    a.card = id.cards().find(card_id);
    a.pos = pos;
    a.dist_m = dist3(pos, {0, 0, 0});
    a.on_screen = true;
    a.hostile = true;
    a.side = augur::SideId{augur::SideId::Kind::Card, idx};
    a.engaged = true;
    a.squad = squad;
    a.voice = true;
    a.slots.type = "card:" + std::string(card_id);
    a.slots.kind = NpcKind::Humanoid;
    a.kind_key = "card:" + std::string(card_id);
    a.scripted = Scripted::None;  // as S7's camps would record it
    a.name = a.card->label_fallback;  // as the core names a card for the feed
    actors.push_back(a);
    return actors.back();
  }
  BarkActor& ally(std::uint64_t h, std::array<float, 3> pos) {
    BarkActor a;
    a.handle = proto::ChrHandle{h};
    a.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, a.handle, 0, 0};
    a.pos = pos;
    a.dist_m = dist3(pos, {0, 0, 0});
    a.on_screen = true;
    a.side = augur::SideId{};  // the Tarnished's side
    a.engaged = true;
    a.voice = true;
    a.slots.profile = a.slots.type = "persona:blaidd_test";
    a.slots.kind = NpcKind::Named;
    a.kind_key = "persona:blaidd_test";
    a.persona = 0;
    a.name = "Ally";
    actors.push_back(a);
    return actors.back();
  }
  BarkActor& who(std::uint64_t h) {
    for (BarkActor& a : actors) {
      if (a.handle.raw == h) return a;
    }
    FAIL("no actor");
    return actors.front();
  }

  BarkWorld world() const {
    BarkWorld w;
    w.now = PaceClock{now, static_cast<PlayMs>(now)};
    w.active = true;
    w.player_pos = std::array<float, 3>{0, 0, 0};
    w.epoch = epoch;
    w.conversation_open = conversation_open;
    w.quiet_until = quiet_until;
    w.native_talk = native_talk;
    w.actors = actors;
    return w;
  }
  augur::Event event(augur::EventKind k, float conf = 1.0f) {
    augur::Event e;
    e.id = augur::EventId{steps + 1, 0};
    e.kind = std::move(k);
    e.t_mono_ms = now;
    e.t_play_ms = now;
    e.confidence = conf;
    return e;
  }
  // One step at `now`, with the stand-in's acknowledgements of the last step's new views first.
  void step(std::vector<augur::Event> events = {}) {
    ++steps;
    for (std::size_t i = 0; i < events.size(); ++i) events[i].id = augur::EventId{steps, static_cast<std::uint16_t>(i)};
    std::vector<std::uint32_t> pending;
    pending.swap(to_ack);
    for (const std::uint32_t v : pending) {
      proto::UiEvent ui{proto::UiEvent::BarkShown{v, now}};
      BarksIn in;
      in.world = world();
      in.ui = &ui;
      take(barks.step(std::move(in), ctx));
    }
    BarksIn in;
    in.events = &events;
    in.world = world();
    in.own.host = host;
    heard.expire(now);
    if (hearing) in.own.heard = &heard;
    in.live = live;
    in.live.heard = &heard;
    const std::optional<proto::LlmEvent> ev = std::exchange(answer, std::nullopt);
    in.live.llm = ev ? &*ev : nullptr;
    take(barks.step(std::move(in), ctx));
  }
  void take(BarksOut out) {
    for (const BarkNote& n : out.notes) {
      notes.push_back(n);
      if (n.what == BarkNote::What::Admitted && n.live) {
        live_ids.push_back(n.id);
      } else if (n.what == BarkNote::What::Admitted && ack) {
        to_ack.push_back(n.id);
      }
    }
    for (const proto::BarkView& v : out.views) {
      if (std::erase(live_ids, v.id) != 0 && ack) to_ack.push_back(v.id);
    }
    std::move(out.requests.begin(), out.requests.end(), std::back_inserter(asked));
    cancelled.insert(cancelled.end(), out.cancels.begin(), out.cancels.end());
    std::move(out.calls.begin(), out.calls.end(), std::back_inserter(calls));
    for (augur::Event& e : out.said) {
      e.id = augur::EventId{1000000 + said.size(), 0};
      const auto& s = std::get<augur::NpcSaid>(e.kind);
      heard.add(HeardLine{e, who(s.speaker.handle.raw).name, s.to ? who(s.to->handle.raw).name : std::string(), now,
                          now + 6000});
      said.push_back(std::move(e));
    }
    refused = std::move(out.refused);
    views = std::move(out.views);
  }
  void run_to(Mono until) {
    while (now + 100 <= until) {
      now += 100;
      step();
    }
  }
  [[nodiscard]] std::vector<const BarkNote*> admitted() const {
    std::vector<const BarkNote*> out;
    for (const BarkNote& n : notes) {
      if (n.what == BarkNote::What::Admitted) out.push_back(&n);
    }
    return out;
  }
};

}  // namespace

TEST_CASE("barks: an engaged card says a seed of its card, shown, heard as a K NpcSaid, let go after the feed's 4 s") {
  Fight f;
  f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1}, 0.9f)});
  REQUIRE(f.admitted().size() == 1);
  const BarkNote line = *f.admitted()[0];  // a copy: the notes grow
  CHECK(line.trigger == "engaged");
  const auto& seeds = f.id.cards().find("godrick_soldier")->seed.at("engaged");
  CHECK(std::find(seeds.begin(), seeds.end(), line.text) != seeds.end());
  REQUIRE(f.views.size() == 1);
  CHECK(f.views[0].deadline_ms == 2500);
  CHECK(f.views[0].name == "Castle soldier");  // the feed's name, its label_fallback (an on-screen label has none)
  CHECK(f.views[0].surface == proto::BarkSurface::Label);
  CHECK_FALSE(f.views[0].shown);
  f.run_to(100);
  REQUIRE(f.said.size() == 1);
  const auto& npc_said = std::get<augur::NpcSaid>(f.said[0].kind);
  CHECK(npc_said.motive == augur::Motive::Engaged);
  CHECK_FALSE(npc_said.to);
  CHECK(*npc_said.text == line.text);
  CHECK(f.said[0].event_class == augur::Class::K);
  CHECK(f.said[0].ttl_ms == std::optional<std::uint32_t>{6000});
  REQUIRE(f.views.size() == 1);
  CHECK(f.views[0].shown);
  f.run_to(4000);
  CHECK(f.views.size() == 1);
  f.run_to(4100);
  CHECK(f.views.empty());
}

TEST_CASE("barks: a line never drawn by its deadline is let go, and the overlay's Late drops it at once") {
  Fight f;
  f.ack = false;
  f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1}, 0.9f)});
  REQUIRE(f.views.size() == 1);
  f.run_to(2900);
  CHECK(f.views.size() == 1);
  f.run_to(3000);  // 2.5 s and the 500 ms grace
  CHECK(f.views.empty());
  REQUIRE(f.notes.back().what == BarkNote::What::Dropped);
  CHECK(f.notes.back().why == "late");
  CHECK(f.said.empty());
  f.card(0x102, "godrick_soldier", {7, 0, 0}, 2);
  f.now = 30000;
  f.step({f.event(augur::Engaged{card_ref(0x102, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 2}, 0.9f)});
  REQUIRE(f.views.size() == 1);
  proto::UiEvent late{proto::UiEvent::BarkDropped{f.views[0].id, proto::BarkDrop::Late}};
  BarksIn in;
  in.world = f.world();
  in.ui = &late;
  f.take(f.barks.step(std::move(in), f.ctx));
  CHECK(f.views.empty());
  CHECK(f.notes.back().why == "late");
}

TEST_CASE("barks: the input epoch drops a waiting request and a line on screen; the quiet after a conversation holds") {
  Fight f;
  f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
  f.card(0x201, "vulgar_militia", {8, 0, 0}, 2);
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1}, 0.9f)});
  f.now = 500;
  f.step({f.event(augur::Engaged{card_ref(0x201, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 2}, 0.9f)});
  CHECK(f.barks.pacer().waiting() == 1);  // the gap holds it
  f.now = 600;
  f.epoch = 1;  // the talk key opened the box
  f.step();
  CHECK(f.barks.pacer().waiting() == 0);
  CHECK(f.views.empty());  // the shown line went too
  CHECK(f.notes.back().why == "epoch");
  f.run_to(3000);
  CHECK(f.admitted().size() == 1);
  // A conversation ended: no own-initiative line for 3 s.
  f.now = 30000;
  f.quiet_until = 33000;
  f.card(0x102, "godrick_soldier", {7, 0, 0}, 3);
  f.step({f.event(augur::Engaged{card_ref(0x102, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 3}, 0.9f)});
  CHECK(f.admitted().size() == 1);
  f.conversation_open = true;
  f.now = 40000;
  f.card(0x103, "godrick_soldier", {7, 1, 0}, 4);
  f.step({f.event(augur::Engaged{card_ref(0x103, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 4}, 0.9f)});
  CHECK(f.admitted().size() == 1);
  f.conversation_open = false;
  f.now = 50000;
  f.step({f.event(augur::Engaged{card_ref(0x103, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 4}, 0.9f)});
  CHECK(f.admitted().size() == 2);
}

TEST_CASE("barks: a line nobody said names the nearest speaker held back, and the rule (the event monitor)") {
  Fight f;
  f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
  f.card(0x102, "godrick_soldier", {9, 0, 0}, 2);
  const auto engaged = [&](std::uint64_t h) {
    return f.event(augur::Engaged{card_ref(h, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1}, 0.9f);
  };
  f.step({engaged(0x101)});
  REQUIRE(f.admitted().size() == 1);
  CHECK(f.refused.empty());  // it spoke: nothing to tell
  CHECK(f.notes.front().who == card_ref(0x101, 0));
  // The same card's cooldown, with when it lets go.
  f.now = 400;
  f.step({engaged(0x101)});
  REQUIRE(f.refused.size() == 1);
  CHECK(f.refused[0].trigger == "engaged");
  CHECK(f.refused[0].speaker == proto::ChrHandle{0x101});
  CHECK(f.refused[0].who == card_ref(0x101, 0));
  CHECK(f.refused[0].why == "pace:cooldown");
  CHECK(f.refused[0].until > f.now);
  CHECK(f.refused[0].at == f.now);
  // A gate, with no time of its own.
  f.now = 500;
  f.conversation_open = true;
  f.step({engaged(0x101)});
  REQUIRE(f.refused.size() == 1);
  CHECK(f.refused[0].why == "gate:conversation");
  CHECK(f.refused[0].until == 0);
  // An event that is no trigger's tells nothing.
  f.step({f.event(augur::MountChanged{true})});
  CHECK(f.refused.empty());
}

TEST_CASE("barks: a request the pacer lets go tells why: held by the gap past its deadline, or its gate closed") {
  for (const bool gate_closes : {false, true}) {
    CAPTURE(gate_closes);
    Fight f;
    f.behaviour.pacing.gap_s = 10.0f;  // longer than the trigger's own 3 s, so the second one's line grows late
    f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
    f.card(0x201, "vulgar_militia", {8, 0, 0}, 2);
    f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1}, 0.9f)});
    f.now = 500;
    f.step({f.event(augur::Engaged{card_ref(0x201, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 2}, 0.9f)});
    REQUIRE(f.barks.pacer().waiting() == 1);
    CHECK(f.refused.empty());  // still waiting
    if (gate_closes) f.conversation_open = true;
    std::vector<Refused> told;
    while (told.empty() && f.now < 10000) {
      f.now += 100;
      f.step();
      told = f.refused;
    }
    REQUIRE(told.size() == 1);
    CHECK(told[0].speaker == proto::ChrHandle{0x201});
    CHECK(told[0].why == (gate_closes ? "gate:conversation" : "pace:gap"));
    CHECK(f.barks.pacer().waiting() == 0);
    CHECK(f.admitted().size() == 1);
  }
}

TEST_CASE("barks: a pool-only trigger asks for nothing until pools exist, and lock-on alone says nothing (#771)") {
  Fight f;
  f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
  augur::Disengaged left{card_ref(0x101, 0), augur::ActorRef::player(), true, augur::DisengageWhy::Distance};
  f.step({f.event(left)});
  CHECK(f.admitted().empty());
  CHECK(f.barks.pacer().waiting() == 0);
  f.now = 1000;
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::LockOnly, 1}, 0.3f)});
  CHECK(f.admitted().empty());
}

TEST_CASE("barks: generated lines (pools, part b): a pool-only trigger speaks once its key holds one; they lead") {
  Fight f;
  PoolCache pools;
  f.barks.set_pools(&pools);
  f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
  const Card& c = *f.id.cards().find("godrick_soldier");
  REQUIRE_FALSE(c.variants.empty());
  {
    proto::db::PoolRows r;
    r.card = c.id;
    r.card_hash = c.hash;
    r.variant = c.variants[0].id;
    const std::string at = c.id + "@" + c.hash + "/" + c.variants[0].id + "/";
    r.lines = {{11, at + "foe_fled/vs:tarnished", "Run, then, and keep running."},
               {12, at + "engaged/vs:tarnished", "An invented first line."},
               {13, at + "engaged/vs:tarnished", "An invented second line."},
               {14, c.id + "@00000000/" + c.variants[0].id + "/engaged/vs:tarnished", "Another hash's line."}};
    pools.fill(r);
  }
  augur::Disengaged left{card_ref(0x101, 0), augur::ActorRef::player(), true, augur::DisengageWhy::Distance};
  f.step({f.event(left)});
  REQUIRE(f.admitted().size() == 1);
  CHECK(f.admitted()[0]->trigger == "foe_fled");
  CHECK(f.admitted()[0]->text == "Run, then, and keep running.");
  CHECK_FALSE(f.admitted()[0]->seed);
  // pool_then_seed: the generated lines come before the card's seeds, for as long as the key has one not said.
  for (int i = 0; i < 2; ++i) {
    f.run_to(f.now + 30000);
    f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1})});
  }
  const auto said = f.admitted();
  REQUIRE(said.size() == 3);
  CHECK(said[1]->trigger == "engaged");
  CHECK_FALSE(said[1]->seed);
  CHECK_FALSE(said[2]->seed);
  CHECK(said[1]->text != said[2]->text);
  for (const BarkNote* n : {said[1], said[2]}) {
    CHECK((n->text == "An invented first line." || n->text == "An invented second line."));
  }
  // O17: a line the player's settings refuse is as if the key did not hold it, a kept line or a card's own.
  f.barks.set_refused([](std::string_view line) { return line.starts_with("An invented"); });
  f.run_to(f.now + 30000);
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1})});
  REQUIRE(f.admitted().size() == 4);
  CHECK(f.admitted()[3]->seed);
  f.barks.set_refused([](std::string_view) { return true; });
  f.run_to(f.now + 30000);
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1})});
  CHECK(f.admitted().size() == 4);  // nothing left to say: silence
  f.barks.set_refused({});
  // Without the cache, the seeds alone, and the pool-only trigger is silent again.
  f.barks.set_pools(nullptr);
  f.run_to(f.now + 30000);
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1})});
  REQUIRE(f.admitted().size() == 5);
  CHECK(f.admitted()[4]->seed);
}

TEST_CASE("serving: a key's lines rotate, a speaker repeats only once it has said them all, the squad never twice") {
  Fight f;
  BarkActor& s = f.card(0x101, "godrick_soldier", {6, 0, 0}, 0);
  s.squad = 0;
  f.behaviour.reactions.at(Reaction::StruckHard).cooldown_s = 0;
  std::vector<std::string> said;
  for (int i = 0; i < 4; ++i) {
    f.now = static_cast<Mono>(i) * 10000;
    augur::Struck hit{augur::ActorRef::player(), card_ref(0x101, 0), true, false, 1, 0.4f, 0};
    f.step({f.event(hit, 0.9f)});
    REQUIRE(f.admitted().size() == static_cast<std::size_t>(i + 1));
    said.push_back(f.admitted().back()->text);
  }
  CHECK(said[0] != said[1]);
  CHECK(said[1] != said[2]);
  CHECK(said[0] != said[2]);
  CHECK(said[3] == said[0]);  // all three said: the least recently said one
  // Serving alone: the squad's last line is never the next, and the rng is the same for the same event.
  BarkState st;
  const std::vector<LineRef> seeds = {{1, "a", false}, {2, "b", false}, {3, "c", false}};
  st.served("k", 7, 9, 1, 100);
  for (int i = 0; i < 20; ++i) {
    LineRng rng = line_rng(augur::EventId{static_cast<std::uint64_t>(i), 0}, 8, 0, 0);
    const auto l = pick_line("k", 8, st.squad_last(9), st, {}, seeds, rng);
    REQUIRE(l);
    CHECK(l->id != 1);
  }
  LineRng a = line_rng(augur::EventId{5, 1}, 8, 0, 0);
  LineRng b = line_rng(augur::EventId{5, 1}, 8, 0, 0);
  LineRng c = line_rng(augur::EventId{5, 1}, 8, 0, 1);
  CHECK(a.next() == b.next());
  CHECK(a.next() != c.next());
  CHECK(label_hold_ms("Short.") == 1800);
  CHECK(label_hold_ms(std::string(100, 'x')) == 3500);
  CHECK(label_hold_ms(std::string(30, 'x')) == 2800);
}

TEST_CASE("barks: the death gloat, from the nearest foe engaged lately, past the gap and a full window") {
  Fight f;
  f.card(0x101, "godrick_soldier", {6, 0, 0}, 1);
  f.step({f.event(augur::Engaged{card_ref(0x101, 0), augur::ActorRef::player(), augur::EngageVia::Hit, 1}, 0.9f)});
  REQUIRE(f.admitted().size() == 1);
  f.now = 500;
  f.who(0x101).engaged = false;  // the fight is over for it; it was in it 0.5 s ago
  f.step({f.event(augur::PlayerDied{})});
  REQUIRE(f.admitted().size() == 2);
  CHECK(f.admitted()[1]->trigger == "player_fell");
  CHECK(f.admitted()[1]->speaker == proto::ChrHandle{0x101});
}

TEST_CASE("barks: NPC 9.11's busy fight, line for line, in both cases") {
  for (const bool blaidd_verified : {true, false}) {
    CAPTURE(blaidd_verified);
    Fight f;
    f.checks.s3_observer = Fight::ci();
    f.checks.s7_npc_last_hit_by = Fight::ci();
    if (blaidd_verified) f.checks.s3_detector["persona:blaidd_test"] = Fight::ci();
    enum : std::uint64_t { S1 = 0x101, S2 = 0x102, S3 = 0x103, M1 = 0x201, M2 = 0x202, B = 0x301 };
    f.card(S1, "godrick_soldier", {4, 0, 0}, 1);
    f.card(S2, "godrick_soldier", {6, 2, 0}, 1);
    f.card(S3, "godrick_soldier", {6, -2, 0}, 1);
    f.card(M1, "vulgar_militia", {-8, 6, 0}, 2);
    f.card(M2, "vulgar_militia", {-9, 8, 0}, 2);
    f.ally(B, {-5, 4, 0});
    const std::uint32_t godrick = static_cast<std::uint32_t>(*f.id.cards().index("godrick_soldier"));
    const std::uint32_t militia = static_cast<std::uint32_t>(*f.id.cards().index("vulgar_militia"));
    const augur::ActorRef blaidd{augur::ActorRef::Kind::Persona, proto::ChrHandle{B}, 0, 0};
    const auto engaged = [&](std::uint64_t h, std::uint32_t card, augur::ActorRef opp, float conf, augur::SquadId sq) {
      return f.event(augur::Engaged{card_ref(h, card), opp, augur::EngageVia::Hit, sq}, conf);
    };
    // 0.0: S1 engages the Tarnished (hit); S2 and S3 within 8 m.
    f.step({engaged(S1, godrick, augur::ActorRef::player(), 0.9f, 1),
            engaged(S2, godrick, augur::ActorRef::player(), 0.6f, 1),
            engaged(S3, godrick, augur::ActorRef::player(), 0.6f, 1)});
    f.run_to(400);
    // 0.5: M1 engages Blaidd, and Blaidd M1.
    f.now = 500;
    f.step({engaged(M1, militia, blaidd, 0.9f, 2),
            f.event(augur::Engaged{blaidd, card_ref(M1, militia), augur::EngageVia::Hit, 0}, 0.9f)});
    f.run_to(2900);
    // 3.0: the Tarnished's heavy blow on S2.
    f.now = 3000;
    f.step({f.event(augur::Struck{augur::ActorRef::player(), card_ref(S2, godrick), true, false, 1, 0.35f, 0}, 0.9f)});
    f.run_to(5900);
    // 6.0: M2's heavy blow on Blaidd.
    f.now = 6000;
    f.step({f.event(augur::Struck{card_ref(M2, militia), blaidd, true, false, 1, 0.35f, 0}, 0.9f)});
    f.run_to(8900);
    // 9.0: the Tarnished kills S1.
    f.now = 9000;
    f.who(S1).dead = true;
    f.who(S1).engaged = false;
    augur::AllyDied died_s1;
    died_s1.victim = card_ref(S1, godrick);
    died_s1.side = augur::SideId{augur::SideId::Kind::Card, godrick};
    died_s1.witnesses = {proto::ChrHandle{S2}, proto::ChrHandle{S3}};
    f.step({f.event(died_s1), f.event(augur::KilledNear{augur::CardId{godrick}, {}})});
    f.run_to(13900);
    // 14.0: M1 below a quarter of its health.
    f.now = 14000;
    f.step({f.event(augur::LowHp{card_ref(M1, militia), 0.2f}, 0.95f)});
    f.run_to(20900);
    // 21.0: S3 engages again after a pause.
    f.now = 21000;
    f.step({engaged(S3, godrick, augur::ActorRef::player(), 0.9f, 1)});
    f.run_to(29900);
    // 30.0: the Tarnished kills M1.
    f.now = 30000;
    f.who(M1).dead = true;
    f.who(M1).engaged = false;
    augur::AllyDied died_m1;
    died_m1.victim = card_ref(M1, militia);
    died_m1.side = augur::SideId{augur::SideId::Kind::Card, militia};
    died_m1.witnesses = {proto::ChrHandle{M2}};
    f.step({f.event(died_m1)});
    f.run_to(40000);
    std::vector<std::pair<Mono, std::uint64_t>> want = {{0, S1},    {2500, M1},  {6000, B},
                                                        {9000, S2}, {14000, M1}, {21000, S3}};
    if (!blaidd_verified) want = {{0, S1}, {2500, M1}, {9000, S2}, {14000, M1}, {21000, S3}, {30000, M2}};
    const auto lines = f.admitted();
    REQUIRE(lines.size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
      CAPTURE(i);
      CHECK(lines[i]->at == want[i].first);
      CHECK(lines[i]->speaker.raw == want[i].second);
    }
    // Every line shown before its deadline, none closer than 2.5 s, no group twice within 8 s.
    std::vector<const BarkNote*> shown;
    for (const BarkNote& n : f.notes) {
      if (n.what == BarkNote::What::Shown) shown.push_back(&n);
    }
    REQUIRE(shown.size() == want.size());
    for (std::size_t i = 0; i < shown.size(); ++i) {
      CHECK(shown[i]->at < shown[i]->deadline);
      if (i > 0) CHECK(shown[i]->at - shown[i - 1]->at >= 2500);
      for (std::size_t j = 0; j < i; ++j) {
        if (shown[j]->group == shown[i]->group) CHECK(shown[i]->at - shown[j]->at >= 8000);
      }
    }
  }
}

TEST_CASE("barks: NpcSaid's motive is the catalogue's id, in its order, and its golden form names it") {
  for (std::size_t i = 0; i < kReactionCount; ++i) {
    const auto r = static_cast<Reaction>(i);
    CHECK(std::string_view(augur::to_string(motive_of(r))) == kReactionIds[i]);
  }
  CHECK(std::string_view(augur::to_string(augur::Motive::Reply)) == "reply");
  CHECK(std::string_view(augur::to_string(augur::Motive::Autonomy)) == "autonomy");
  augur::Event e;
  e.kind =
      augur::NpcSaid{card_ref(0x101, 2), std::nullopt, nullptr, std::nullopt, 1, augur::Motive::Idle, std::nullopt};
  const auto j = augur::event_json(e, [](augur::ChrHandle) { return std::string("h1"); });
  CHECK(j["payload"]["motive"] == "idle");
  CHECK(j["payload"]["speaker"] == "card:2.0#h1");
  CHECK(j["payload"]["to"].is_null());
}

TEST_CASE("barks: a persona at a stage that bars its combat keys says none; at a stage with its own set, that set") {
  // The ally's track: its base stage, one at which it cannot fight (`fights = false`), then one with its own lines.
  const nlohmann::json own_set = {{"struck_hard", {"Again, then.", "Is that the best of it?", "Nothing. I stand."}}};
  for (const std::size_t stage : {std::size_t{0}, std::size_t{1}, std::size_t{2}}) {
    CAPTURE(stage);
    Fight f;
    f.checks.s3_observer = Fight::ci();
    f.checks.s7_npc_last_hit_by = Fight::ci();
    f.checks.s3_detector["persona:blaidd_test"] = Fight::ci();
    ContentPack pack;
    Persona p = f.personas.persona(0);
    for (const char* sid : {"shut", "turned"}) {
      p.stages.push_back(PersonaStage{});
      p.stages.back().id = sid;
      p.stages.back().when = "true";
    }
    p.stages[1].fights = false;
    p.record["stages"] = nlohmann::json::array(
        {{{"id", "base"}}, {{"id", "shut"}, {"fights", false}}, {{"id", "turned"}, {"seed", own_set}}});
    pack.personas.push_back(std::move(p));
    f.personas = Directory::build(std::move(pack), Realm::Eval, f.predicates);
    f.barks.set_content(&f.triggers, &f.personas);
    f.host.stage = [stage](std::size_t) { return stage; };
    enum : std::uint64_t { M = 0x201, B = 0x301 };
    f.card(M, "vulgar_militia", {-8, 6, 0}, 2);
    // Called to a fight far from where its stage stands: the talk guard (O219) holds its talk and own lines, not these.
    f.ally(B, {-5, 4, 0}).stage_hold = StageHold::Away;
    const std::uint32_t militia = static_cast<std::uint32_t>(*f.id.cards().index("vulgar_militia"));
    const augur::ActorRef blaidd{augur::ActorRef::Kind::Persona, proto::ChrHandle{B}, 0, 0};
    f.step({f.event(augur::Struck{card_ref(M, militia), blaidd, true, false, 1, 0.35f, 0}, 0.9f)});
    f.run_to(3000);
    std::vector<const BarkNote*> said;
    for (const BarkNote* n : f.admitted()) {
      if (n->speaker.raw == B) said.push_back(n);
    }
    if (stage == 1) {
      CHECK(said.empty());
      continue;
    }
    REQUIRE(said.size() == 1);
    CHECK(said[0]->trigger == "struck_hard");
    const nlohmann::json& set = stage == 2 ? own_set.at("struck_hard") : f.personas.persona(0).record["seed"]["struck_hard"];
    CHECK(std::find(set.begin(), set.end(), said[0]->text) != set.end());
  }
}

namespace {

// Three soldiers of one camp at rest, the Tarnished 12 m off and unseen, their sleep signal verified and reading them
// awake (S8): A stands at its post, C 14 m from it, and B walks up to A.
struct Camp : Fight {
  enum : std::uint64_t { A = 0x101, B = 0x102, C = 0x103 };
  Camp() {
    checks.s8_sleep["card:godrick_soldier"] = ci();
    hearing = true;
    card(A, "godrick_soldier", {12, 0, 0}, 1);
    card(B, "godrick_soldier", {12, 30, 0}, 1);
    card(C, "godrick_soldier", {12, -14, 0}, 1);
    for (BarkActor& a : actors) {
      a.engaged = false;
      a.asleep = false;
    }
    step();
  }
  void meet() {
    who(B).pos = {12, 3, 0};
    who(B).dist_m = dist3(who(B).pos, {0, 0, 0});
  }
  const Card& soldier() const { return *id.cards().find("godrick_soldier"); }
  bool seed_of(const std::string& key, const std::string& text) const {
    const auto& lines = soldier().seed.at(key);
    return std::find(lines.begin(), lines.end(), text) != lines.end();
  }
};

}  // namespace

TEST_CASE("barks: a camp at rest (NPC §9.8): one greets the one who came near, who answers, and it ends by itself") {
  Camp f;
  f.meet();
  f.run_to(30000);
  const auto lines = f.admitted();
  // The example's three lines: A greets B, B answers, A answers back, and B is still cooling down.
  REQUIRE(lines.size() == 3);
  CHECK(lines[0]->trigger == "greet_npc");
  CHECK(lines[0]->speaker.raw == Camp::A);  // the nearer the Tarnished
  CHECK(f.seed_of("greet_npc", lines[0]->text));
  CHECK(lines[1]->trigger == "answer");
  CHECK(lines[1]->speaker.raw == Camp::B);
  CHECK(f.seed_of("answer", lines[1]->text));
  CHECK(lines[2]->trigger == "answer");
  CHECK(lines[2]->speaker.raw == Camp::A);
  CHECK(lines[2]->text != lines[1]->text);
  CHECK(lines[1]->at - lines[0]->at >= 2500);  // the pacing's gap
  REQUIRE(f.said.size() == 3);
  for (std::size_t i = 0; i < 3; ++i) {
    const auto& s = std::get<augur::NpcSaid>(f.said[i].kind);
    REQUIRE(s.to);
    CHECK(s.to->handle.raw == (s.speaker.handle.raw == Camp::A ? Camp::B : Camp::A));
    CHECK(f.said[i].object == s.to);
  }
  // The pair greets again only after its 300 s, whoever comes near whom.
  f.who(Camp::B).pos = {12, 30, 0};
  f.run_to(60000);
  f.meet();
  f.run_to(90000);
  CHECK(f.admitted().size() == 3);
}

TEST_CASE("barks: a greeting or an answer waits for no fight, S8's word, the ambient kinds and the player's switch") {
  const auto silent = [](auto change) {
    Camp f;
    change(f);
    f.meet();
    f.run_to(12000);
    return f.admitted().empty();
  };
  CHECK_FALSE(silent([](Camp&) {}));
  CHECK(silent([](Camp& f) { f.checks.s8_sleep.clear(); }));                        // S8 not verified
  CHECK(silent([](Camp& f) { f.who(Camp::A).asleep = f.who(Camp::B).asleep = true; }));
  CHECK(silent([](Camp& f) { f.who(Camp::C).engaged = true; }));                    // a fight beside them
  CHECK(silent([](Camp& f) { f.behaviour.features.npc_to_npc = false; }));
  CHECK(silent([](Camp& f) { f.behaviour.reactions.at(Reaction::GreetNpc).on = false; }));
  CHECK(silent([](Camp& f) { f.who(Camp::A).side.value += 1; }));                    // not of one side
  // One asleep: the other way round, and no answer from a sleeper.
  Camp f;
  f.who(Camp::A).asleep = true;
  f.meet();
  f.run_to(12000);
  REQUIRE(f.admitted().size() == 1);
  CHECK(f.admitted()[0]->speaker.raw == Camp::B);
}

TEST_CASE("barks: a mutter to no one is answered by the nearest card of its side, unless a persona of it heard") {
  Camp f;
  const auto mutter = [&] {
    augur::Event e;
    e.id = augur::EventId{500000 + f.steps, 0};
    e.t_mono_ms = f.now;
    e.kind = augur::NpcSaid{f.who(Camp::C).ref, std::nullopt, std::make_shared<const std::string>("Long night."),
                            std::nullopt, 1, motive_of(Reaction::Idle), std::nullopt};
    f.heard.add(HeardLine{e, "Soldier", "", f.now, f.now + 6000});
  };
  mutter();
  f.run_to(2000);  // before the one who muttered may answer back, a gap later
  REQUIRE(f.admitted().size() == 1);
  CHECK(f.admitted()[0]->trigger == "answer");
  CHECK(f.admitted()[0]->speaker.raw == Camp::A);
  CHECK(f.said.size() == 1);
  // Its generated lines for a mutter come first, from the key of their own.
  PoolCache pools;
  f.barks.set_pools(&pools);
  proto::db::PoolRows r;
  r.card = f.soldier().id;
  r.card_hash = f.soldier().hash;
  r.variant = f.soldier().variants[0].id;
  r.lines = {{21, r.card + "@" + r.card_hash + "/" + r.variant + "/answer:idle/-:-:-", "Longer than the last one."}};
  pools.fill(r);
  f.run_to(40000);
  const std::size_t earlier = f.admitted().size();
  mutter();
  f.run_to(42000);
  REQUIRE(f.admitted().size() == earlier + 1);
  CHECK(f.admitted().back()->text == "Longer than the last one.");
  CHECK_FALSE(f.admitted().back()->seed);
  // A persona of the camp's side within hearing: its own to answer, or to leave.
  f.run_to(80000);
  const std::size_t before = f.admitted().size();
  BarkActor& p = f.ally(0x301, {12, -10, 0});
  p.engaged = false;
  p.side = f.who(Camp::C).side;
  mutter();
  f.run_to(83000);
  CHECK(f.admitted().size() == before);
}

namespace {

// The camp with a model to call: one soldier's own thought on its autonomy tick (NPC §9.9).
struct Quiet : Camp {
  Lexicon lexicon = lexicon_of(pack_of(shipped_with()));
  SpeechSanitizer sanitizer;
  std::vector<ContentFile> prompts;
  std::vector<std::string> names = {"Galen Ashmark"};

  Quiet() {
    for (const ContentFile& f : builtin_content()) {
      if (f.path.starts_with("prompts/pool/") || f.path.starts_with("prompts/live/") ||
          f.path.starts_with("prompts/registers/")) {
        prompts.push_back(f);
      }
    }
    live.speech = true;
    live.prompts = prompts;
    live.words = &id.cards().words;
    live.lexicon = &lexicon;
    live.sanitizer = &sanitizer;
    live.player_names = names;
  }
  // The autonomy ticks of these on the next step, a tenth of a second on.
  void tick(std::vector<std::uint64_t> who_of) {
    now += 100;
    std::vector<augur::Event> ev;
    for (const std::uint64_t h : who_of) ev.push_back(event(augur::AutonomyTick{who(h).ref}));
    step(std::move(ev));
  }
  void reply(std::string text, proto::ErrorClass error = proto::ErrorClass::None) {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = asked.back().id;
    e.chat.emplace();
    e.chat->text = std::move(text);
    e.chat->error = error;
    answer = std::move(e);
    now += 100;
    step();
  }
  // The why of each live line let go.
  std::vector<std::string> let_go() const {
    std::vector<std::string> out;
    for (const BarkNote& n : notes) {
      if (n.live && n.what == BarkNote::What::Dropped) out.push_back(n.why);
    }
    return out;
  }
  std::size_t shown() const {
    return static_cast<std::size_t>(std::count_if(
        notes.begin(), notes.end(), [](const BarkNote& n) { return n.live && n.what == BarkNote::What::Shown; }));
  }
  std::string prompt(proto::Role role) const {
    std::string out;
    for (const proto::Message& m : std::get<proto::ChatRequest>(asked.back().body).messages) {
      if (m.role != role) continue;
      for (const proto::Part& p : m.parts) out += p.text;
    }
    return out;
  }
};

}  // namespace

TEST_CASE("barks: a card's own live line (NPC §9.9): the nearest one's, on bark_live, shown and answered by its own") {
  Quiet f;
  f.tick({Camp::C, Camp::A});  // C 18 m off, A 12 m
  REQUIRE(f.asked.size() == 1);
  CHECK(f.asked[0].id >= kLiveLineRequests);
  CHECK(f.asked[0].id < kMemoryRequests);
  const auto& chat = std::get<proto::ChatRequest>(f.asked[0].body);
  CHECK(chat.slot == proto::kBarkLive);
  CHECK(chat.purpose == proto::Purpose::OwnInitiative);
  CHECK(f.prompt(proto::Role::System).find(f.soldier().what_they_are) != std::string::npos);
  const std::string task = f.prompt(proto::Role::User);
  CHECK(task.find("One of their own is near.") != std::string::npos);  // C, 14 m from A; B is 30 m off
  CHECK(task.find("to one of their own or to themselves") != std::string::npos);
  CHECK(task.find("has just said") == std::string::npos);
  CHECK(task.find("{{") == std::string::npos);
  REQUIRE(f.calls.size() == 1);
  CHECK(f.calls[0].what == CallNote::What::Sent);
  CHECK(f.calls[0].speaker == f.soldier().label_fallback);
  // One at a time: C's own tick asks for nothing while A's is out.
  f.tick({Camp::C});
  CHECK(f.asked.size() == 1);
  f.reply("  \"The wind has teeth up here.\" ");
  REQUIRE(f.views.size() == 1);
  CHECK(f.views[0].text == "The wind has teeth up here.");
  CHECK(f.views[0].speaker.raw == Camp::A);
  CHECK(f.views[0].name == f.soldier().label_fallback);
  CHECK_FALSE(f.barks.live().calling());
  f.now += 100;
  f.step();
  CHECK(f.shown() == 1);
  REQUIRE(f.said.size() == 1);
  const auto& s = std::get<augur::NpcSaid>(f.said[0].kind);
  CHECK(s.motive == augur::Motive::Autonomy);
  CHECK_FALSE(s.to);
  // C, the nearest of its own, answers it from its own lines, a gap later; A answers that, and there the talk ends, C's
  // own answers cooling down (NPC §9.8's table).
  f.run_to(f.now + 16000);
  const auto lines = f.admitted();
  REQUIRE(lines.size() == 3);
  CHECK(lines[1]->trigger == "answer");
  CHECK(lines[1]->speaker.raw == Camp::C);
  CHECK(lines[2]->trigger == "answer");
  CHECK(lines[2]->speaker.raw == Camp::A);
}

TEST_CASE("barks: a card's live line turns to its subjects by the clock, and knows its state, the hour and its lines") {
  Quiet f;
  Card posted = f.soldier();
  posted.subjects = {"the long watch", "the bread that never comes"};
  f.who(Camp::A).card = &posted;
  f.who(Camp::A).hp = 0.3f;
  f.who(Camp::C).pos = {12, -40, 0};
  f.tick({Camp::A});
  REQUIRE(f.asked.size() == 1);
  std::string task = f.prompt(proto::Role::User);
  const bool watch = task.find("Their thoughts may turn to the long watch.") != std::string::npos;
  CHECK(watch != (task.find("Their thoughts may turn to the bread that never comes.") != std::string::npos));
  CHECK(task.find("The speaker is badly hurt.") != std::string::npos);
  CHECK(task.find("No one of their own is near.") != std::string::npos);
  CHECK(task.find("says aloud now, to themselves.") != std::string::npos);
  f.reply("Cold comfort, this post.");
  f.run_to(f.now + 1000);
  CHECK(f.shown() == 1);
  // The next tick, a period later: the other subject; what it said a moment ago is told only within a minute.
  f.run_to(f.now + 121000);
  f.tick({Camp::A});
  REQUIRE(f.asked.size() == 2);
  task = f.prompt(proto::Role::User);
  CHECK(watch == (task.find("Their thoughts may turn to the bread that never comes.") != std::string::npos));
  CHECK(task.find("Cold comfort") == std::string::npos);
  f.reply("Bread. I dream of bread.");
  f.run_to(f.now + 40000);
  f.behaviour.autonomy.period_s = 30;
  f.barks.clear_generic();  // a rest lifts its cooldown, and forgets its lines too
  f.tick({Camp::A});
  REQUIRE(f.asked.size() == 3);
  CHECK(f.prompt(proto::Role::User).find("I dream of bread") == std::string::npos);
  f.reply("Hush now.");
  f.run_to(f.now + 31000);
  f.tick({Camp::A});
  REQUIRE(f.asked.size() == 4);
  CHECK(f.prompt(proto::Role::User).find("- \"Hush now.\"") != std::string::npos);
}

TEST_CASE("barks: a card's live line waits on the model, S8's word, a fight, an exchange and the switches") {
  const auto asks = [](auto change) {
    Quiet f;
    change(f);
    f.tick({Camp::A});
    return f.asked.size() == 1;
  };
  CHECK(asks([](Quiet&) {}));
  CHECK_FALSE(asks([](Quiet& f) { f.live.speech = false; }));
  CHECK_FALSE(asks([](Quiet& f) { f.live.prompts = {}; }));
  CHECK_FALSE(asks([](Quiet& f) { f.checks.s8_sleep.clear(); }));
  CHECK_FALSE(asks([](Quiet& f) { f.who(Camp::A).asleep = true; }));
  CHECK_FALSE(asks([](Quiet& f) { f.who(Camp::C).engaged = true; }));
  CHECK_FALSE(asks([](Quiet& f) { f.who(Camp::A).dist_m = 21.0f; }));  // beyond range.hear_m
  CHECK_FALSE(asks([](Quiet& f) { f.conversation_open = true; }));
  CHECK_FALSE(asks([](Quiet& f) { f.behaviour.autonomy.enabled = false; }));
  CHECK_FALSE(asks([](Quiet& f) { f.behaviour.features.barks = false; }));
  CHECK(asks([](Quiet& f) { f.behaviour.features.speak_up = false; }));  // the personas' switch, not theirs
  CHECK_FALSE(asks([](Quiet& f) {  // an exchange under way: someone has just greeted it
    augur::Event e;
    e.id = augur::EventId{500000, 0};
    e.kind = augur::NpcSaid{f.who(Camp::C).ref, f.who(Camp::A).ref, std::make_shared<const std::string>("You there."),
                            std::nullopt, 1, motive_of(Reaction::GreetNpc), std::nullopt};
    f.heard.add(HeardLine{e, "Soldier", "Soldier", f.now, f.now + 6000});
  }));
}

TEST_CASE("barks: a card's live line that fails, is silence or breaks the rules shows nothing, and keeps its period") {
  const auto ends = [](std::string text, proto::ErrorClass error = proto::ErrorClass::None) {
    Quiet f;
    f.tick({Camp::A});
    REQUIRE(f.asked.size() == 1);
    f.reply(std::move(text), error);
    f.run_to(f.now + 500);
    CHECK(f.shown() == 0);
    CHECK(f.views.empty());
    f.tick({Camp::A});  // its period runs from the call
    CHECK(f.asked.size() == 1);
    REQUIRE(f.let_go().size() == 1);
    return f.let_go()[0] + (f.calls.size() == 2 ? " withheld" : "");
  };
  CHECK(ends("", proto::ErrorClass::Server) == "failed");
  CHECK(ends(".") == "silence");
  CHECK(ends("") == "silence");
  CHECK(ends("Galen Ashmark, I know that name.") == "failed withheld");
  CHECK(ends("As an NPC I would say nothing here at all.") == "failed withheld");
  // No answer in its time, a conversation, a new epoch and the speaker gone: the call is let go.
  const auto cut = [](auto change) {
    Quiet f;
    f.tick({Camp::A});
    REQUIRE(f.asked.size() == 1);
    change(f);
    f.now += 100;
    f.step();
    CHECK(f.cancelled == std::vector<proto::RequestId>{f.asked[0].id});
    REQUIRE(f.let_go().size() == 1);
    f.reply("Too late now.");
    CHECK(f.views.empty());
    return f.let_go()[0];
  };
  CHECK(cut([](Quiet& f) { f.now += kLiveCallMs; }) == "failed");
  CHECK(cut([](Quiet& f) { f.conversation_open = true; }) == "conversation");
  CHECK(cut([](Quiet& f) { ++f.epoch; }) == "epoch");
  CHECK(cut([](Quiet& f) { f.who(Camp::A).dead = true; }) == "gone");
  // A fight that starts before the answer: the line is not shown.
  Quiet f;
  f.tick({Camp::A});
  f.who(Camp::C).engaged = true;
  f.reply("The wind has teeth up here.");
  CHECK(f.views.empty());
  CHECK(f.let_go() == std::vector<std::string>{"gate:fight"});
}

TEST_CASE("barks: a persona with its written lines alone in a fight: one of them at once, and no model asked") {
  for (const bool written : {false, true}) {
    CAPTURE(written);
    Quiet f;
    f.live.fight = true;
    f.checks.s3_observer = Quiet::ci();
    f.checks.s7_npc_last_hit_by = Quiet::ci();
    f.checks.s3_detector["persona:blaidd_test"] = Quiet::ci();
    ContentPack pack;
    Persona p = f.personas.persona(0);
    p.stages[0].written = written;
    const std::optional<Card> card = persona_bark_card(p);
    REQUIRE(card.has_value());
    REQUIRE(card->variants.front().written == written);
    f.live.persona_card = [&](std::size_t) { return &*card; };
    pack.personas.push_back(std::move(p));
    f.personas = Directory::build(std::move(pack), Realm::Eval, f.predicates);
    f.barks.set_content(&f.triggers, &f.personas);
    enum : std::uint64_t { B = 0x301 };
    f.actors.clear();
    f.card(0x201, "vulgar_militia", {-8, 6, 0}, 2);
    f.ally(B, {-5, 4, 0});
    const std::uint32_t militia = static_cast<std::uint32_t>(*f.id.cards().index("vulgar_militia"));
    const augur::ActorRef blaidd{augur::ActorRef::Kind::Persona, proto::ChrHandle{B}, 0, 0};
    f.now += 100;
    f.step({f.event(augur::Struck{card_ref(0x201, militia), blaidd, true, false, 1, 0.35f, 0}, 0.9f)});
    CHECK(f.asked.size() == (written ? 0u : 1u));
    REQUIRE(f.views.size() == (written ? 1u : 0u));
    if (!written) continue;
    const nlohmann::json& set = f.personas.persona(0).record["seed"]["struck_hard"];
    CHECK(std::find(set.begin(), set.end(), f.views[0].text) != set.end());
  }
}

namespace {

// Two soldiers of one camp fighting the Tarnished, with calls let go for their lines (O262).
struct Skirmish : Quiet {
  Skirmish() {
    live.fight = true;
    checks.s7_npc_last_hit_by = ci();
    for (BarkActor& a : actors) a.engaged = true;
  }
  // The Tarnished's heavy blow on one of them, a tenth of a second on.
  void blow(std::uint64_t h) {
    now += 100;
    step({event(augur::Struck{augur::ActorRef::player(), who(h).ref, true, false, 1, 0.35f, 0})});
  }
  const proto::ChatRequest& chat() const { return std::get<proto::ChatRequest>(asked.back().body); }
  std::vector<std::string> shown_texts() const {
    std::vector<std::string> out;
    for (const augur::Event& e : said) out.push_back(*std::get<augur::NpcSaid>(e.kind).text);
    return out;
  }
};

}  // namespace

TEST_CASE("barks: a fighter's line as the fight goes (O262): one call for one moment, on Combat's slot, shown at once") {
  Skirmish f;
  f.run_to(3000);
  CHECK(f.asked.empty());  // nothing is asked for while nothing happens
  f.blow(Camp::A);
  REQUIRE(f.asked.size() == 1);
  CHECK(f.asked[0].id >= kFightRequests);
  CHECK(f.asked[0].id < kMemoryRequests);
  CHECK(f.chat().slot == proto::kBarkFight);
  CHECK(f.chat().purpose == proto::Purpose::OwnInitiative);
  CHECK(f.views.empty());
  REQUIRE(f.admitted().size() == 1);
  CHECK(f.admitted()[0]->live);
  CHECK_FALSE(f.admitted()[0]->seed);
  const std::string task = f.prompt(proto::Role::User);
  CHECK(f.prompt(proto::Role::System).find(f.soldier().what_they_are) != std::string::npos);
  CHECK(task.find("a heavy blow from the Tarnished has just landed on the speaker") != std::string::npos);
  CHECK(task.find("Write the one line the speaker gives now") != std::string::npos);
  CHECK(task.find("JSON") == std::string::npos);
  CHECK(task.find("{{") == std::string::npos);
  CHECK(task.find("{%") == std::string::npos);
  // One at a time: another's moment while the call runs waits for the pacing as ever and asks for nothing.
  f.blow(Camp::B);
  CHECK(f.asked.size() == 1);
  f.reply("\"My arm is numb with it!\"");
  REQUIRE(f.views.size() == 1);
  CHECK(f.views[0].text == "My arm is numb with it!");
  CHECK(f.views[0].speaker.raw == Camp::A);
  CHECK(f.views[0].id == f.admitted()[0]->id);
  f.now += 100;
  f.step();
  CHECK(f.shown() == 1);
  CHECK(f.shown_texts() == std::vector<std::string>{"My arm is numb with it!"});
  // The next one's prompt says what was said in this fight.
  f.run_to(f.now + 20000);
  f.blow(Camp::B);
  REQUIRE(f.asked.size() == 2);
  CHECK(f.prompt(proto::Role::User).find("My arm is numb with it!") != std::string::npos);
}

TEST_CASE("barks: a fighter's call says that the Tarnished struck first where it was seen, and against them alone") {
  const auto told = [](bool calm_before, bool other) {
    Skirmish f;
    for (ContentFile& p : f.prompts) {
      if (p.path == "prompts/pool/02_task.j2") p.text += "\nStruck first: <{{ struck_first }}>";
    }
    f.live.prompts = f.prompts;
    f.who(Camp::A).hostile = !calm_before;
    f.who(Camp::A).hp = 1.0f;
    f.run_to(3000);
    f.who(Camp::A).hostile = true;
    f.who(Camp::A).hp = 0.6f;
    f.now += 100;
    const augur::ActorRef by = other ? card_ref(0x777, 0) : augur::ActorRef::player();
    f.step({f.event(augur::Struck{by, f.who(Camp::A).ref, true, false, 1, 0.4f, 0})});
    if (f.asked.size() != 1) return std::string("no call");
    const std::string task = f.prompt(proto::Role::User);
    const std::size_t at = task.find("Struck first: ");
    return at == std::string::npos ? std::string("no word") : task.substr(at, task.find('>', at) + 1 - at);
  };
  CHECK(told(true, false) == "Struck first: <now>");
  CHECK(told(false, false) == "Struck first: <>");
  CHECK(told(true, true) == "Struck first: <>");
}

TEST_CASE("barks: the moment's own words say who struck first, in the three moments of being struck alone") {
  const Skirmish f;
  const Card card = f.soldier();
  const auto told = [&](const char* trigger, StruckFirst::When when) {
    FightAsk ask;
    ask.card = &card;
    ask.key = PoolKey{card.id, card.hash, card.variants[0].id, trigger, "vs:tarnished"};
    ask.struck_first = when;
    const auto sent = fight_messages(f.prompts, ask);
    REQUIRE(sent.has_value());
    std::string all;
    for (const proto::Message& m : *sent) {
      for (const proto::Part& part : m.parts) all += part.text;
    }
    return all;
  };
  using enum StruckFirst::When;
  const std::string first = "The Tarnished, a living warrior, struck first; the speaker had no quarrel with them.";
  for (const char* trigger : {"struck_hard", "low_hp"}) {
    CAPTURE(trigger);
    CHECK(told(trigger, Now).find(first) != std::string::npos);
    CHECK(told(trigger, Earlier) == told(trigger, Now));
    CHECK(told(trigger, No).find("struck first") == std::string::npos);
  }
  CHECK(told("engaged", Now).find("The moment: the Tarnished, a living warrior, has just struck the speaker") !=
        std::string::npos);
  CHECK(told("engaged", Now).find("caught sight") == std::string::npos);
  CHECK(told("engaged", No).find("has just caught sight of the Tarnished") != std::string::npos);
  CHECK(told("engaged", Earlier) == told("engaged", No));
  for (const char* trigger : {"ally_fell", "foe_fell"}) CHECK(told(trigger, Now) == told(trigger, No));
}

TEST_CASE("barks: a fighter who asks nothing once struck first has a short line there, and asks elsewhere") {
  const auto questions = [](bool asks, bool struck_first) {
    Skirmish f;
    Card c = f.soldier();
    c.asks_when_struck = asks;
    f.who(Camp::A).card = &c;
    f.who(Camp::A).hostile = !struck_first;
    f.who(Camp::A).hp = 1.0f;
    f.run_to(3000);
    f.who(Camp::A).hostile = true;
    f.who(Camp::A).hp = 0.6f;
    std::size_t n = 0;
    for (std::size_t blows = 1; blows <= 40; ++blows) {
      f.blow(Camp::A);
      REQUIRE(f.asked.size() == blows);
      n += f.prompt(proto::Role::User).find("one short question") != std::string::npos ? 1 : 0;
      f.reply("\"That one bit deep, number " + std::to_string(blows) + ".\"");
      f.run_to(f.now + 60000);
    }
    return n;
  };
  CHECK(questions(true, true) > 0);
  CHECK(questions(false, true) == 0);
  CHECK(questions(false, false) > 0);
}

TEST_CASE("barks: no line in a second and a half, a failure or a refused line: one of the fighter's written lines") {
  const auto ends = [](auto how) {
    Skirmish f;
    f.blow(Camp::A);
    REQUIRE(f.asked.size() == 1);
    how(f);
    REQUIRE(f.views.size() == 1);
    CHECK(f.seed_of("struck_hard", f.views[0].text));
    CHECK(f.views[0].id == f.admitted()[0]->id);
    CHECK(f.admitted().size() == 1);  // the moment's one place in the pacing
    f.now += 100;
    f.step();
    CHECK(f.said.size() == 1);
    CHECK(f.let_go().empty());
    return f.cancelled.size();
  };
  CHECK(ends([](Skirmish& f) { f.reply("", proto::ErrorClass::Server); }) == 0);
  CHECK(ends([](Skirmish& f) { f.reply(""); }) == 0);
  CHECK(ends([](Skirmish& f) { f.reply("As an AI I cannot say that."); }) == 0);
  CHECK(ends([](Skirmish& f) { f.reply("Galen Ashmark, stand still!"); }) == 0);
  CHECK(ends([](Skirmish& f) { f.run_to(f.now + kFightWaitMs); }) == 1);
  // A moment with no written lines is let go instead.
  Skirmish f;
  augur::Disengaged left{f.who(Camp::A).ref, augur::ActorRef::player(), true, augur::DisengageWhy::Distance};
  f.now += 100;
  f.step({f.event(left)});
  REQUIRE(f.asked.size() == 1);
  CHECK(f.prompt(proto::Role::User).find("has just broken off and run") != std::string::npos);
  f.reply("", proto::ErrorClass::Server);
  CHECK(f.views.empty());
  CHECK(f.let_go() == std::vector<std::string>{"failed"});
}

TEST_CASE("barks: a fighter's call is let go with its moment: a conversation, a new epoch, the speaker's death") {
  const auto cut = [](auto change) {
    Skirmish f;
    f.blow(Camp::A);
    REQUIRE(f.asked.size() == 1);
    change(f);
    f.now += 100;
    f.step();
    CHECK(f.cancelled == std::vector<proto::RequestId>{f.asked[0].id});
    f.reply("Too late now.");
    CHECK(f.views.empty());
    CHECK(f.said.empty());
    CHECK(f.let_go().size() == 1);
  };
  cut([](Skirmish& f) { f.conversation_open = true; });
  cut([](Skirmish& f) { ++f.epoch; });
  cut([](Skirmish& f) { f.who(Camp::A).dead = true; });
}

TEST_CASE("barks: New lines in a fight off: the written lines at once, and a moment without any says nothing") {
  Skirmish f;
  f.live.fight = false;
  f.blow(Camp::A);
  CHECK(f.asked.empty());
  REQUIRE(f.views.size() == 1);
  CHECK(f.seed_of("struck_hard", f.views[0].text));
  Skirmish g;
  g.live.fight = false;
  augur::Disengaged left{g.who(Camp::A).ref, augur::ActorRef::player(), true, augur::DisengageWhy::Distance};
  g.now += 100;
  g.step({g.event(left)});
  CHECK(g.admitted().empty());
}

TEST_CASE("fight lines: the shapes differ, questions stay rare, and a call to their own needs one near") {
  std::array<int, 5> alone{};
  std::array<int, 5> among{};
  constexpr int kMany = 4000;
  for (int i = 0; i < kMany; ++i) {
    LineRng rng = line_rng(augur::EventId{static_cast<std::uint64_t>(i + 1), 0}, 0x101, 0, 7);
    LineRng rng2 = rng;
    ++alone[static_cast<std::size_t>(fight_shape(Reaction::Engaged, 0, rng))];
    ++among[static_cast<std::size_t>(fight_shape(Reaction::Engaged, 2, rng2))];
  }
  CHECK(alone[static_cast<std::size_t>(FightShape::Call)] == 0);
  CHECK(among[static_cast<std::size_t>(FightShape::Call)] > kMany / 10);
  CHECK(among[static_cast<std::size_t>(FightShape::Ask)] < kMany / 5);
  CHECK(among[static_cast<std::size_t>(FightShape::Cry)] > kMany / 20);
}
