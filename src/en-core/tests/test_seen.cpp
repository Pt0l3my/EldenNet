// What the Tarnished perceived lately (seen.hpp; SP7): which events reach Home, as what, and for how long. The rig's
// invented personas and invented cards.
#include <doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "conversation/rig.hpp"
#include "en/core/seen.hpp"

namespace en::core::test {
namespace {

using proto::SeenActor;
using proto::SeenKind;

augur::Event event(augur::EventKind kind, bool seen = true, augur::Class cls = augur::Class::P,
                   std::uint64_t t_play = 0) {
  augur::Event e;
  e.kind = std::move(kind);
  e.event_class = cls;
  e.seen = seen;
  e.t_play_ms = t_play;
  e.journey = 1;
  return e;
}

std::vector<Card> cards() {
  Card c;
  c.label_fallback = "Marsh guard";
  return {c};
}

augur::ActorRef persona(std::size_t i) {
  return augur::ActorRef{augur::ActorRef::Kind::Persona, {}, static_cast<std::uint32_t>(i), 0};
}
augur::ActorRef card(std::uint32_t i) { return augur::ActorRef{augur::ActorRef::Kind::Card, {}, i, 0}; }

}  // namespace

TEST_CASE("seen_event: only what the Tarnished perceived, never a transient event") {
  Rig rig;
  const std::vector<Card> c = cards();
  CHECK(seen_event(event(augur::PlayerDied{}), rig.cast(), c).has_value());
  CHECK_FALSE(seen_event(event(augur::PlayerDied{}, false), rig.cast(), c).has_value());
  CHECK_FALSE(seen_event(event(augur::PlayerDied{}, true, augur::Class::T), rig.cast(), c).has_value());
}

TEST_CASE("seen_event: the kinds shown, each other kind left out") {
  Rig rig;
  const std::vector<Card> c = cards();
  std::vector<std::string> shown;
  const auto probe = [&]<std::size_t... I>(std::index_sequence<I...>) {
    (
        [&] {
          std::variant_alternative_t<I, augur::EventKind> k{};
          if (seen_event(event(k), rig.cast(), c)) shown.emplace_back(augur::kind_name(I));
        }(),
        ...);
  };
  probe(std::make_index_sequence<augur::kKindCount>{});
  // NativeTalkEnded shows with a persona (below), not without. A new kind is a choice to make here, and in SeenKind.
  CHECK(shown == std::vector<std::string>{"GraceRested", "GraceLit", "BossFightStarted", "BossFightEnded",
                                          "PersonaSeen", "PersonaAttacked", "PersonaDied", "FoughtBeside",
                                          "PlayerDied", "MountChanged", "Struck", "LowHp", "Engaged", "Disengaged",
                                          "AllyDied", "CritLanded"});
  augur::NativeTalkEnded talk;
  talk.persona = augur::PersonaId{0};
  CHECK(seen_event(event(talk), rig.cast(), c)->kind == SeenKind::NativeTalk);
  // The death a great fight ended in is told once, as the Tarnished's.
  augur::BossFightEnded lost;
  lost.outcome = augur::BossOutcome::Death;
  CHECK_FALSE(seen_event(event(lost), rig.cast(), c).has_value());
}

TEST_CASE("seen_event: the actors, a persona by its id, a card by its own words, anyone else with neither") {
  Rig rig;
  const std::vector<Card> c = cards();
  const std::size_t wren = rig.cast().find("wren").value();
  augur::Struck s;
  s.vic = augur::ActorRef::player();
  s.att = card(0);
  s.hard = true;
  const auto hit = seen_event(event(s, true, augur::Class::K), rig.cast(), c);
  REQUIRE(hit.has_value());
  CHECK(hit->who == SeenActor{SeenActor::Kind::Tarnished, "", ""});
  CHECK(hit->other == SeenActor{SeenActor::Kind::Other, "", "Marsh guard"});
  CHECK(hit->hard);
  CHECK_FALSE(hit->unseen);
  s.att.reset();
  CHECK_FALSE(seen_event(event(s, true, augur::Class::K), rig.cast(), c)->unseen);  // not known who
  s.unseen = true;
  CHECK(seen_event(event(s, true, augur::Class::K), rig.cast(), c)->unseen);

  augur::Engaged g{persona(wren), augur::ActorRef::mute(proto::ChrHandle{0x900}), {}, 0};
  const auto fight = seen_event(event(g, true, augur::Class::K), rig.cast(), c);
  REQUIRE(fight.has_value());
  CHECK(fight->who == SeenActor{SeenActor::Kind::Persona, "wren", ""});
  CHECK(fight->other == SeenActor{SeenActor::Kind::Other, "", ""});
  // An index past the cast or the cards names nobody.
  g.subject = persona(999);
  g.opponent = card(999);
  const auto lost = seen_event(event(g, true, augur::Class::K), rig.cast(), c);
  CHECK(lost->who == SeenActor{SeenActor::Kind::Other, "", ""});
  CHECK(lost->other == SeenActor{SeenActor::Kind::Other, "", ""});
}

TEST_CASE("SeenLog: the stored ones newest first and bounded, the short-lived ones until their time") {
  Rig rig;
  const std::vector<Card> c = cards();
  SeenLog log;
  for (std::uint64_t i = 0; i < kSeenKept + 5; ++i) {
    log.note(event(augur::PlayerDied{}, true, augur::Class::P, i), rig.cast(), c);
  }
  log.note(event(augur::PlayerDied{}, false, augur::Class::P, 900), rig.cast(), c);        // not perceived
  log.note(event(augur::MountChanged{true}, true, augur::Class::K, 901), rig.cast(), c);  // short-lived: the store's

  augur::KStore live;
  const auto put = [&](const char* key, augur::EventKind kind, bool seen, augur::Mono now, std::uint32_t ttl_s) {
    augur::Event e = event(std::move(kind), false, augur::Class::K);
    e.key = std::make_shared<const std::string>(key);
    e.t_mono_ms = now;
    (void)live.put(e, 0, now, 0, ttl_s);
    e.seen = seen;  // the audience is resolved after the put, then frozen
    live.freeze(e);
  };
  put("mount", augur::MountChanged{true}, true, 1000, 30);
  put("low", augur::LowHp{augur::ActorRef::player(), 0.2f}, true, 2000, 10);
  put("far", augur::LowHp{card(0), 0.2f}, false, 3000, 30);  // not perceived

  proto::SeenEvents v = log.view(live, 3000, rig.cast(), c);
  REQUIRE(v.recent.size() == kSeenKept);
  CHECK(v.recent.front().t_play_ms == kSeenKept + 4);
  CHECK(v.recent.back().t_play_ms == 5);
  REQUIRE(v.all.size() == kSeenKept + 6);  // both kinds, the newest first; the one not perceived never
  CHECK(v.all.front().kind == SeenKind::Mounted);
  CHECK(v.all.back().t_play_ms == 0);
  REQUIRE(v.now.size() == 2);
  CHECK(v.now[0].kind == SeenKind::LowHp);  // the newest first
  CHECK(v.now[1].kind == SeenKind::Mounted);
  v = log.view(live, 12000, rig.cast(), c);  // the wound's 10 s are over
  REQUIRE(v.now.size() == 1);
  CHECK(v.now[0].kind == SeenKind::Mounted);
  // A long fight's short-lived ones fill the whole list, never the stored ones' own.
  for (std::uint64_t i = 0; i < kSeenAllKept + 5; ++i) {
    log.note(event(augur::MountChanged{true}, true, augur::Class::K, 1000 + i), rig.cast(), c);
  }
  v = log.view(live, 12000, rig.cast(), c);
  CHECK(v.all.size() == kSeenAllKept);
  CHECK(v.recent.size() == kSeenKept);
  log.clear();
  v = log.view(live, 12000, rig.cast(), c);
  CHECK(v.recent.empty());
  CHECK(v.all.empty());
}

}  // namespace en::core::test
