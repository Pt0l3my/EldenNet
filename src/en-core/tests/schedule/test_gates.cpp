// The gates and the speaker rules (bark_world.hpp; NPC §9.2, §9.4): each gate alone on a world built by hand, the
// checks record's every gate holding with nothing verified (unknown means held), each one released by its check in the
// eval's realm alone, and each speaker rule with its ties.
#include <doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/core/bark_world.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

struct Rig {
  Identity id = loaded(shipped_with());
  Triggers triggers = *Triggers::from(pack_of(shipped_with()).others);
  Behaviour behaviour;
  ChecksRecord checks;
  BarkWorld w;
  BarkContext ctx;

  Rig() {
    w.active = true;
    w.player_pos = std::array<float, 3>{0, 0, 0};
    ctx.types = &id.types();
    ctx.realm = Realm::Eval;
    ctx.limits = triggers.limits();
  }
  BarkContext& c() {
    ctx.behaviour = &behaviour;
    ctx.checks = &checks;
    return ctx;
  }
  static Verification ci() { return Verification{true, true}; }

  // A castle soldier at `pos`, engaged with the Tarnished; its card recorded `scripted` as given.
  BarkActor& soldier(std::uint64_t h, std::array<float, 3> pos, Scripted scripted = Scripted::None) {
    BarkActor a;
    a.handle = proto::ChrHandle{h};
    const auto idx = id.cards().index("godrick_soldier");
    a.ref = augur::ActorRef{augur::ActorRef::Kind::Card, a.handle, static_cast<std::uint32_t>(*idx), 0};
    a.card = id.cards().find("godrick_soldier");
    a.pos = pos;
    a.dist_m = dist3(pos, {0, 0, 0});
    a.on_screen = true;
    a.hostile = true;
    a.side = augur::SideId{augur::SideId::Kind::Card, static_cast<std::uint32_t>(*idx)};
    a.engaged = true;
    a.voice = true;
    a.slots.type = "card:godrick_soldier";
    a.slots.kind = NpcKind::Humanoid;
    a.kind_key = "card:godrick_soldier";
    a.scripted = scripted;
    a.voicer = scripted == Scripted::None ? Voicer::None : Voicer::Card;
    w.actors.push_back(a);
    return w.actors.back();
  }
  BarkActor& persona(std::uint64_t h, std::array<float, 3> pos) {
    BarkActor a;
    a.handle = proto::ChrHandle{h};
    a.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, a.handle, 0, 0};
    a.pos = pos;
    a.dist_m = dist3(pos, {0, 0, 0});
    a.on_screen = true;
    a.voice = true;
    a.engaged = true;
    a.slots.profile = a.slots.type = "persona:lantern_keeper";
    a.slots.kind = NpcKind::Named;
    a.kind_key = "persona:lantern_keeper";
    w.actors.push_back(a);
    return w.actors.back();
  }
  BarkActor& other(std::uint64_t h, std::array<float, 3> pos, Voicer v, std::string key) {
    BarkActor a;
    a.handle = proto::ChrHandle{h};
    a.ref = augur::ActorRef::mute(a.handle);
    a.pos = pos;
    a.dist_m = dist3(pos, {0, 0, 0});
    a.voicer = v;
    a.kind_key = std::move(key);
    a.slots.type = "unknown";
    w.actors.push_back(a);
    return w.actors.back();
  }
  Held held(std::string_view trigger, std::uint64_t h, float conf = 1.0f, GateAt at = GateAt::Request) {
    LineAsk ask;
    ask.trigger = triggers.find(trigger);
    REQUIRE(ask.trigger != nullptr);
    ask.confidence = conf;
    ask.epoch = w.epoch;
    const BarkActor* a = w.find(proto::ChrHandle{h});
    REQUIRE(a != nullptr);
    return gate(ask, *a, w, c(), at);
  }
};

}  // namespace

TEST_CASE("gates: with the shipped record nothing is verified, and every line is held") {
  Rig r;
  r.soldier(1, {5, 0, 0}, Scripted::Unknown);
  r.persona(2, {30, 0, 0});
  CHECK(r.held("engaged", 1) == Held::ScriptedNear);  // its own card is not recorded `scripted = "none"`
  CHECK(r.held("engaged", 2) == Held::BeforeS3);      // no persona own-initiative line before S3
  // The card recorded "none": the line passes; the calm line still waits for S8.
  r.w.actors[0].scripted = Scripted::None;
  r.w.actors[0].voicer = Voicer::None;
  CHECK(r.held("engaged", 1) == Held::None);
  r.w.actors[0].engaged = false;
  r.w.actors[0].pos = {12, 0, 0};
  r.w.actors[0].dist_m = 12;
  CHECK(r.held("idle", 1) == Held::Sleep);
  // A check of the eval's realm never holds in the game's.
  r.checks.s8_sleep["card:godrick_soldier"] = Rig::ci();
  r.w.actors[0].asleep = false;
  r.ctx.realm = Realm::Game;
  CHECK(r.held("idle", 1) == Held::Sleep);
  r.ctx.realm = Realm::Eval;
  CHECK(r.held("idle", 1) == Held::None);
}

TEST_CASE("gates: the scripted-line rule, before and after S3") {
  Rig r;
  r.soldier(1, {5, 0, 0});
  r.persona(2, {5, 14, 0});  // 14 m from the soldier
  CHECK(r.held("engaged", 1) == Held::PersonaNear);
  r.w.actors[1].pos = {5, 16, 0};
  CHECK(r.held("engaged", 1) == Held::None);
  // A merchant (a non-persona kind that may voice scripted lines) within 20 m, its detector unverified.
  r.other(3, {5, 18, 0}, Voicer::Merchant, "merchant");
  CHECK(r.held("engaged", 1) == Held::ScriptedNear);
  r.checks.s3_detector["merchant"] = Rig::ci();
  CHECK(r.held("engaged", 1) == Held::None);
  r.other(4, {5, 10, 0}, Voicer::Named, "named:7001");  // within 15 m: the rule before S3
  r.checks.s3_detector["named:7001"] = Rig::ci();
  CHECK(r.held("engaged", 1) == Held::PersonaNear);
  r.checks.s3_observer = Rig::ci();
  CHECK(r.held("engaged", 1) == Held::None);
  // With S3's observer, a persona's combat line needs its own kind's detector.
  CHECK(r.held("engaged", 2) == Held::Scripted);
  r.checks.s3_detector["persona:lantern_keeper"] = Rig::ci();
  CHECK(r.held("engaged", 2) == Held::None);
  // A native talk within 20 m of the Tarnished holds every line; a persona's also for 3 s after it ends.
  r.w.native_talk = true;
  CHECK(r.held("engaged", 1) == Held::NativeTalk);
  r.w.native_talk = false;
  r.w.native_talk_ended = 1000;
  r.w.now.mono = 3000;
  CHECK(r.held("engaged", 1) == Held::None);
  CHECK(r.held("engaged", 2) == Held::NativeTalk);
  r.w.now.mono = 4000;
  CHECK(r.held("engaged", 2) == Held::None);
  // A creature or a spirit summon does not count.
  r.other(5, {6, 0, 0}, Voicer::None, "creature:troll");
  CHECK(r.held("engaged", 1) == Held::None);
}

TEST_CASE("gates: the line's world: loading, the HUD, banners, the epoch and a conversation") {
  Rig r;
  r.soldier(1, {5, 0, 0});
  CHECK(r.held("player_fell", 1) == Held::None);
  r.w.player_dead = true;  // some seconds before the banner: a foe's line for a comrade must not come in between
  CHECK(r.held("engaged", 1) == Held::Banner);
  CHECK(r.held("player_fell", 1) == Held::None);
  r.w.player_dead = false;
  CHECK(r.held("engaged", 1) == Held::None);
  r.w.banner = 3;
  CHECK(r.held("engaged", 1) == Held::Banner);
  CHECK(r.held("player_fell", 1) == Held::None);  // the gloat, before the death banner
  r.w.banner = 5;
  CHECK(r.held("player_fell", 1) == Held::Banner);
  r.w.banner.reset();
  r.w.hud_default = false;
  CHECK(r.held("engaged", 1) == Held::Hud);
  r.w.hud_default = true;
  r.w.active = false;
  CHECK(r.held("engaged", 1) == Held::Inactive);
  r.w.active = true;
  LineAsk ask{r.triggers.find("engaged"), 1.0f, 0, false};
  r.w.epoch = 2;
  CHECK(gate(ask, r.w.actors[0], r.w, r.c()) == Held::Epoch);
  r.w.epoch = 0;
  r.w.conversation_open = true;
  CHECK(r.held("engaged", 1) == Held::Conversation);
  r.w.conversation_open = false;
  r.w.quiet_until = 5000;
  r.w.now.mono = 4999;
  CHECK(r.held("engaged", 1) == Held::Conversation);
  r.w.now.mono = 5000;
  CHECK(r.held("engaged", 1) == Held::None);
}

TEST_CASE("gates: the speaker: alive, conscious, a voice, allowed, in the fight and in range") {
  Rig r;
  BarkActor& s = r.soldier(1, {5, 0, 0});
  s.dead = true;
  CHECK(r.held("engaged", 1) == Held::Speaker);
  r.w.actors[0].dead = false;
  r.w.actors[0].asleep = true;
  CHECK(r.held("engaged", 1) == Held::Speaker);
  r.w.actors[0].asleep.reset();
  r.w.actors[0].voice = false;
  CHECK(r.held("engaged", 1) == Held::Voice);
  r.w.actors[0].voice = true;
  r.behaviour.features.barks = false;
  CHECK(r.held("engaged", 1) == Held::Allowed);
  r.behaviour.features.barks = true;
  r.behaviour.reactions.at(Reaction::Engaged).on = false;
  CHECK(r.held("engaged", 1) == Held::Allowed);
  r.behaviour.reactions.at(Reaction::Engaged).on = true;
  AllowSet no_combat;
  no_combat.keys[static_cast<std::size_t>(Allow::Combat)] = false;
  r.behaviour.allow["card:godrick_soldier"] = no_combat;
  CHECK(r.held("engaged", 1) == Held::Allowed);
  r.behaviour.allow.clear();
  AllowSet silent;  // `dialogue` off silences it, whatever else is on (DESIGN §7.6)
  silent.keys[static_cast<std::size_t>(Allow::Dialogue)] = false;
  r.behaviour.allow["kind:humanoid"] = silent;
  CHECK(r.held("engaged", 1) == Held::Allowed);
  r.behaviour.allow.clear();
  r.w.actors[0].engaged = false;
  CHECK(r.held("engaged", 1) == Held::NotInFight);
  // The last foe's fall ends the fight: who was in it within 30 s may still say a word of it, and of nothing else.
  CHECK(r.held("foe_fell", 1) == Held::NotInFight);
  const Mono then = std::exchange(r.w.now.mono, 40000);
  r.w.actors[0].engaged_last = 9999;
  CHECK(r.held("foe_fell", 1) == Held::NotInFight);
  r.w.actors[0].engaged_last = 10000;
  CHECK(r.held("foe_fell", 1) == Held::None);
  CHECK(r.held("engaged", 1) == Held::NotInFight);
  r.w.now.mono = then;
  r.w.actors[0].engaged_last = 0;
  r.w.actors[0].engaged = true;
  r.w.actors[0].dist_m = 41;
  CHECK(r.held("engaged", 1) == Held::NotInFight);  // range.fight_m 40
  r.w.actors[0].dist_m = 5;
  CHECK(r.held("engaged", 1, 0.3f) == Held::Confidence);  // lock-on alone (#771)
  CHECK(r.held("engaged", 1, 0.3f, GateAt::Display) == Held::None);
  r.w.actors[0].combat_only = true;  // a bar holder's calm line
  r.checks.s8_sleep["card:godrick_soldier"] = Rig::ci();
  r.w.actors[0].asleep = false;
  CHECK(r.held("idle", 1) == Held::Voice);
}

TEST_CASE("gates: an idle remark's ring, screen and calm") {
  Rig r;
  BarkActor& s = r.soldier(1, {12, 0, 0});
  s.engaged = false;
  s.asleep = false;
  r.checks.s8_sleep["card:godrick_soldier"] = Rig::ci();
  CHECK(r.held("idle", 1) == Held::None);
  const auto at = [&](float x) {
    r.w.actors[0].pos = {x, 0, 0};
    r.w.actors[0].dist_m = x;
    return r.held("idle", 1);
  };
  CHECK(at(7.9f) == Held::IdleRange);
  CHECK(at(20.0f) == Held::None);
  CHECK(at(20.1f) == Held::IdleRange);  // range.hear_m 20
  at(12.0f);
  r.w.actors[0].on_screen = false;
  CHECK(r.held("idle", 1) == Held::IdleRange);
  r.w.actors[0].on_screen = true;
  r.soldier(2, {30, 0, 0});  // an engaged hostile 18 m from it
  CHECK(r.held("idle", 1) == Held::IdleRange);
  r.w.actors[1].pos = {40, 0, 0};
  r.w.actors[1].dist_m = 40;
  CHECK(r.held("idle", 1) == Held::None);
  r.w.actors[0].engaged = true;
  CHECK(r.held("idle", 1) == Held::IdleRange);
}

TEST_CASE("gates: a boss fight plays combat lines alone, of kinds whose every bar holder passes the scripted rule") {
  Rig r;
  r.soldier(1, {5, 0, 0});
  BarkActor& boss = r.other(9, {25, 0, 0}, Voicer::None, "boss:4200000");
  boss.scripted = Scripted::Unknown;
  r.w.boss_active = true;
  r.w.bar_holders = {proto::ChrHandle{9}};
  CHECK(r.held("engaged", 1) == Held::Boss);
  r.w.actors[1].scripted = Scripted::None;
  CHECK(r.held("engaged", 1) == Held::None);
  r.w.actors[0].engaged = false;
  r.w.actors[0].asleep = false;
  r.checks.s8_sleep["card:godrick_soldier"] = Rig::ci();
  r.w.actors[0].pos = {12, 0, 0};
  r.w.actors[0].dist_m = 12;
  CHECK(r.held("idle", 1) == Held::Boss);  // no calm line while boss.active (C8)
  r.w.actors[0].engaged = true;
  AllowSet no_boss;
  no_boss.keys[static_cast<std::size_t>(Allow::BossFight)] = false;
  r.behaviour.allow["card:godrick_soldier"] = no_boss;
  CHECK(r.held("engaged", 1) == Held::Boss);
}

TEST_CASE("gates: the concealed gate passes while neither read is verified, and with them too (no reading yet)") {
  Rig r;
  BarkActor& s = r.soldier(1, {5, 0, 0});
  CHECK_FALSE(concealed(s, r.w, r.c()));
  r.checks.conceal_crouching = Rig::ci();
  CHECK_FALSE(concealed(r.w.actors[0], r.w, r.c()));
  LineAsk ask{r.triggers.find("engaged"), 1.0f, 0, true};
  CHECK(gate(ask, r.w.actors[0], r.w, r.c()) == Held::None);
}

namespace {

augur::Event event_of(augur::EventKind k) {
  augur::Event e;
  e.kind = std::move(k);
  return e;
}

augur::ActorRef card_ref(std::uint64_t h) {
  return augur::ActorRef{augur::ActorRef::Kind::Card, proto::ChrHandle{h}, 0, 0};
}

}  // namespace

TEST_CASE("gates: once every talk is told, someone at peace nearby holds no line, and a foe still does") {
  for (const Voicer kind : {Voicer::Named, Voicer::Merchant}) {
    Rig r;
    r.soldier(1, {5, 0, 0});
    r.other(2, {5, 6, 0}, kind, "bystander");
    CHECK(r.held("engaged", 1) != Held::None);
    r.checks.s3_observer = Rig::ci();
    CHECK(r.held("engaged", 1) == Held::None);
    r.w.native_talk = true;  // heard: the talk itself holds it
    CHECK(r.held("engaged", 1) == Held::NativeTalk);
    r.w.native_talk = false;
    // A foe's shouts are no talk: its own kind's detector is still asked for.
    r.w.actors[1].hostile = true;
    CHECK(r.held("engaged", 1) == Held::ScriptedNear);
    r.w.actors[1].hostile = false;
    r.w.actors[1].engaged = true;
    CHECK(r.held("engaged", 1) == Held::ScriptedNear);
  }
  Rig r;  // and a kind that may shout at any time
  r.checks.s3_observer = Rig::ci();
  r.soldier(1, {5, 0, 0});
  r.other(2, {5, 6, 0}, Voicer::Invader, "invader");
  CHECK(r.held("engaged", 1) == Held::ScriptedNear);
}

TEST_CASE("gates: a call-out's: a calm card's voice with nothing scripted near, and no sleep signal asked for") {
  const auto held = [](auto change) {
    Rig r;
    r.soldier(1, {15, 0, 0}).engaged = false;
    change(r);
    return callout_gate(r.w.actors[0], r.w, r.c());
  };
  CHECK(held([](Rig&) {}) == Held::None);  // the shipped record: S8 is not verified, and is not asked (O44)
  CHECK(held([](Rig& r) { r.w.actors[0].asleep = true; }) == Held::Speaker);
  CHECK(held([](Rig& r) { r.w.actors[0].dead = true; }) == Held::Speaker);
  CHECK(held([](Rig& r) { r.w.actors[0].voice = false; }) == Held::Voice);
  CHECK(held([](Rig& r) { r.w.actors[0].combat_only = true; }) == Held::Voice);
  CHECK(held([](Rig& r) { r.behaviour.features.callout = false; }) == Held::Allowed);
  CHECK(held([](Rig& r) { r.w.active = false; }) == Held::Inactive);
  CHECK(held([](Rig& r) { r.w.hud_default = false; }) == Held::Hud);
  CHECK(held([](Rig& r) { r.w.banner = true; }) == Held::Banner);
  CHECK(held([](Rig& r) { r.w.boss_active = true; }) == Held::Boss);
  CHECK(held([](Rig& r) { r.w.actors[0].engaged = true; }) == Held::Fight);
  CHECK(held([](Rig& r) { r.w.player_engaged = true; }) == Held::Fight);
  CHECK(held([](Rig& r) { r.w.native_talk = true; }) == Held::NativeTalk);
  CHECK(held([](Rig& r) { r.w.actors[0].scripted = Scripted::Unknown, r.w.actors[0].voicer = Voicer::Card; }) ==
        Held::ScriptedNear);
  CHECK(held([](Rig& r) { r.persona(2, {15, 0, 5}); }) == Held::PersonaNear);
  Rig p;
  p.persona(2, {15, 0, 0}).engaged = false;
  CHECK(callout_gate(p.w.actors[0], p.w, p.c()) == Held::Voice);  // a persona is talked with, never called out to
}

TEST_CASE("speaker rules: a place no distance can be told from (a broken read) is near nobody") {
  Rig r;
  const Eligible any = [](const BarkActor&) { return true; };
  r.soldier(1, {5, 0, 0});
  r.w.now.mono = 40000;
  r.w.actors[0].side = augur::SideId{augur::SideId::Kind::Tarnished};
  Trigger side = *r.triggers.find("low_hp");
  side.speaker = SpeakerRule::NearestSideEngaged;
  const augur::Event low = event_of(augur::LowHp{card_ref(1), 0.2f});
  CHECK(pick_speaker(side, low, r.w, any) == proto::ChrHandle{1});
  r.w.actors[0].pos = {1e25f, 0, 0};
  CHECK_FALSE(pick_speaker(side, low, r.w, any));
}

TEST_CASE("speaker rules: each picks by its rule; ties within 2 m prefer on screen, then the lower handle") {
  Rig r;
  const Eligible any = [](const BarkActor&) { return true; };
  r.soldier(1, {5, 0, 0});
  r.soldier(2, {10, 0, 0});
  r.soldier(3, {15, 0, 0});
  r.w.now.mono = 40000;
  // Subject: the event's actor, if eligible.
  const augur::Event low = event_of(augur::LowHp{card_ref(2), 0.2f});
  CHECK(pick_speaker(*r.triggers.find("low_hp"), low, r.w, any) == proto::ChrHandle{2});
  CHECK_FALSE(pick_speaker(*r.triggers.find("low_hp"), low, r.w, [](const BarkActor& a) { return a.handle.raw != 2; }));
  // The death gloat: engaged lately, within 20 m, hostile, nearest.
  const augur::Event died = event_of(augur::PlayerDied{});
  r.w.actors[0].engaged = false;
  r.w.actors[0].engaged_last = 5000;  // 35 s ago
  CHECK(pick_speaker(*r.triggers.find("player_fell"), died, r.w, any) == proto::ChrHandle{2});
  r.w.actors[0].engaged_last = 15000;  // 25 s ago
  CHECK(pick_speaker(*r.triggers.find("player_fell"), died, r.w, any) == proto::ChrHandle{1});
  // The victim's side: the nearest live witness within 20 m of the death point.
  r.w.actors[2].dead = true;
  augur::AllyDied ad;
  ad.victim = card_ref(3);
  ad.side = r.w.actors[2].side;
  const augur::Event fell = event_of(ad);
  CHECK(pick_speaker(*r.triggers.find("ally_fell"), fell, r.w, any) == proto::ChrHandle{2});
  r.w.actors[1].side = augur::SideId{augur::SideId::Kind::Team, 6};
  CHECK(pick_speaker(*r.triggers.find("ally_fell"), fell, r.w, any) == proto::ChrHandle{1});
  r.w.actors[0].pos = {36, 0, 0};  // 21 m from the death point
  CHECK_FALSE(pick_speaker(*r.triggers.find("ally_fell"), fell, r.w, any));
  // FoeKilled: the killer.
  const augur::Event killed = event_of(augur::FoeKilled{card_ref(3), card_ref(2)});
  const Trigger* by_killer = nullptr;
  for (const Trigger* t : r.triggers.on(*augur::kind_index("FoeKilled"))) {
    if (t->speaker == SpeakerRule::Killer) by_killer = t;
  }
  REQUIRE(by_killer != nullptr);
  CHECK(pick_speaker(*by_killer, killed, r.w, any) == proto::ChrHandle{2});
  // KilledNear: the Tarnished's side alone, and no character is on it before S7.
  augur::KilledNear kn;
  CHECK_FALSE(pick_speaker(*r.triggers.find("foe_fell"), event_of(kn), r.w, any));
  r.w.actors[1].side = augur::SideId{};  // the Tarnished's side, as a test world may say
  r.w.actors[1].engaged_last = 39000;
  CHECK(pick_speaker(*r.triggers.find("foe_fell"), event_of(kn), r.w, any) == proto::ChrHandle{2});
}

TEST_CASE("speaker rules: a deed's nearest witness: a persona that saw it, never a card or one that only heard") {
  Rig r;
  const Eligible any = [](const BarkActor&) { return true; };
  r.soldier(1, {3, 0, 0});
  for (const int p : {0, 1, 2}) {
    BarkActor& a = r.soldier(static_cast<std::uint64_t>(10 + p), {6.0f + 4.0f * static_cast<float>(p), 0, 0});
    a.persona = p;
    a.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, a.handle, static_cast<std::uint32_t>(p), 0};
  }
  r.w.now.mono = 1000;
  augur::Event kill = event_of(augur::KilledNear{});
  const Trigger& t = *r.triggers.find("saw_kill");
  CHECK(t.speaker == SpeakerRule::NearestWitness);
  CHECK_FALSE(pick_speaker(t, kill, r.w, any));  // nobody saw it
  kill.audience.push_back(augur::AudienceEntry{augur::PersonaId{0}});
  kill.audience.back().how = augur::How::Overheard;
  kill.audience.push_back(augur::AudienceEntry{augur::PersonaId{1}});
  kill.audience.push_back(augur::AudienceEntry{augur::PersonaId{2}});
  CHECK(pick_speaker(t, kill, r.w, any) == proto::ChrHandle{11});
  CHECK(pick_speaker(t, kill, r.w, [](const BarkActor& a) { return a.handle.raw != 11; }) == proto::ChrHandle{12});
  augur::Event won = event_of(augur::BossFightEnded{});
  won.audience = kill.audience;
  CHECK(pick_speaker(*r.triggers.find("saw_victory"), won, r.w, any) == proto::ChrHandle{11});
}

TEST_CASE("speaker rules: a tie within 2 m goes to the one on screen, then to the lower handle") {
  Rig r;
  const Eligible any = [](const BarkActor&) { return true; };
  r.soldier(7, {5, 0, 0}).on_screen = false;
  r.soldier(4, {6.5f, 0, 0});
  r.soldier(5, {6.0f, 0, 0});
  r.w.now.mono = 1000;
  const augur::Event died = event_of(augur::PlayerDied{});
  CHECK(pick_speaker(*r.triggers.find("player_fell"), died, r.w, any) == proto::ChrHandle{4});
  r.w.actors[0].on_screen = true;
  CHECK(pick_speaker(*r.triggers.find("player_fell"), died, r.w, any) == proto::ChrHandle{4});
  r.w.actors[1].pos = {7.5f, 0, 0};  // 2.5 m from the nearest: no longer a tie
  r.w.actors[2].pos = {7.5f, 0, 0};
  CHECK(pick_speaker(*r.triggers.find("player_fell"), died, r.w, any) == proto::ChrHandle{7});
}
