// What the Tarnished perceived lately (seen.hpp).
#include "en/core/seen.hpp"

#include <algorithm>
#include <type_traits>
#include <variant>

namespace en::core {

using proto::SeenActor;
using proto::SeenKind;

SeenActor seen_actor(const augur::ActorRef& a, const Directory& cast, std::span<const Card> cards) {
  SeenActor out;
  switch (a.kind) {
    case augur::ActorRef::Kind::Player:
      out.kind = SeenActor::Kind::Tarnished;
      break;
    case augur::ActorRef::Kind::Persona:
      out.kind = SeenActor::Kind::Other;
      if (a.id < cast.size()) {
        out.kind = SeenActor::Kind::Persona;
        out.persona = cast.persona(a.id).id;
      }
      break;
    case augur::ActorRef::Kind::Card:
      out.kind = SeenActor::Kind::Other;
      if (a.id < cards.size()) out.label = cards[a.id].label_fallback;
      break;
    case augur::ActorRef::Kind::Mute:
      out.kind = SeenActor::Kind::Other;
      break;
  }
  return out;
}

std::optional<proto::SeenEvent> seen_event(const augur::Event& e, const Directory& cast, std::span<const Card> cards) {
  if (!e.seen || e.event_class == augur::Class::T) return std::nullopt;
  proto::SeenEvent out;
  out.journey = static_cast<std::uint16_t>(e.journey + 1);  // the store's number, from 1
  out.t_play_ms = e.t_play_ms;
  const auto act = [&](const augur::ActorRef& a) { return seen_actor(a, cast, cards); };
  const auto persona = [&](augur::PersonaId p) {
    return act(augur::ActorRef{augur::ActorRef::Kind::Persona, {}, p.index, 0});
  };
  const bool shown = std::visit(
      [&](const auto& k) {
        using K = std::decay_t<decltype(k)>;
        if constexpr (std::is_same_v<K, augur::Struck>) {
          out.kind = SeenKind::Struck;
          out.who = act(k.vic);
          if (k.att) out.other = act(*k.att);
          out.hard = k.hard;
          out.unseen = k.unseen;
        } else if constexpr (std::is_same_v<K, augur::LowHp>) {
          out.kind = SeenKind::LowHp;
          out.who = act(k.subject);
        } else if constexpr (std::is_same_v<K, augur::Engaged>) {
          out.kind = SeenKind::Engaged;
          out.who = act(k.subject);
          out.other = act(k.opponent);
        } else if constexpr (std::is_same_v<K, augur::Disengaged>) {
          out.kind = SeenKind::Disengaged;
          out.who = act(k.subject);
          out.other = act(k.opponent);
          out.fled = k.fled;
        } else if constexpr (std::is_same_v<K, augur::AllyDied>) {
          out.kind = SeenKind::Fell;
          out.who = act(k.victim);
        } else if constexpr (std::is_same_v<K, augur::CritLanded>) {
          out.kind = SeenKind::CritLanded;
          out.who = act(k.victim);
        } else if constexpr (std::is_same_v<K, augur::MountChanged>) {
          out.kind = k.riding ? SeenKind::Mounted : SeenKind::Dismounted;
          out.who = act(augur::ActorRef::player());
        } else if constexpr (std::is_same_v<K, augur::GraceRested>) {
          out.kind = SeenKind::GraceRested;
        } else if constexpr (std::is_same_v<K, augur::GraceLit>) {
          out.kind = SeenKind::GraceLit;
        } else if constexpr (std::is_same_v<K, augur::BossFightStarted>) {
          out.kind = SeenKind::GreatFightBegan;
        } else if constexpr (std::is_same_v<K, augur::BossFightEnded>) {
          if (k.outcome == augur::BossOutcome::Death) return false;  // the Tarnished's death says it
          out.kind = k.outcome == augur::BossOutcome::Victory ? SeenKind::GreatFightWon
                     : k.outcome == augur::BossOutcome::Left  ? SeenKind::GreatFightLeft
                                                              : SeenKind::GreatFightOver;
        } else if constexpr (std::is_same_v<K, augur::PersonaSeen>) {
          out.kind = SeenKind::PersonaSeen;
          out.who = persona(k.persona);
        } else if constexpr (std::is_same_v<K, augur::PersonaAttacked>) {
          out.kind = SeenKind::PersonaAttacked;
          out.who = persona(k.persona);
        } else if constexpr (std::is_same_v<K, augur::PersonaDied>) {
          out.kind = SeenKind::PersonaDied;
          out.who = persona(k.persona);
          out.by_tarnished = k.by_player;
        } else if constexpr (std::is_same_v<K, augur::FoughtBeside>) {
          out.kind = SeenKind::FoughtBeside;
          out.who = persona(k.persona);
        } else if constexpr (std::is_same_v<K, augur::NativeTalkEnded>) {
          if (!k.persona) return false;
          out.kind = SeenKind::NativeTalk;
          out.who = persona(*k.persona);
        } else if constexpr (std::is_same_v<K, augur::PlayerDied>) {
          out.kind = SeenKind::PlayerDied;
          out.who = act(augur::ActorRef::player());
        } else {
          return false;
        }
        return true;
      },
      e.kind);
  if (!shown) return std::nullopt;
  return out;
}

void SeenLog::note(const augur::Event& e, const Directory& cast, std::span<const Card> cards) {
  if (e.event_class != augur::Class::P) return;  // a short-lived one is the live store's
  const auto s = seen_event(e, cast, cards);
  if (!s) return;
  kept_.push_back(*s);
  while (kept_.size() > kSeenKept) kept_.pop_front();
}

proto::SeenEvents SeenLog::view(const augur::KStore& live, Mono now, const Directory& cast,
                                std::span<const Card> cards) const {
  proto::SeenEvents out;
  std::vector<const augur::KEntry*> held;
  for (const augur::KEntry& e : live.entries()) {
    if (e.event.seen && now < e.expires) held.push_back(&e);
  }
  std::stable_sort(held.begin(), held.end(),
                   [](const augur::KEntry* a, const augur::KEntry* b) { return a->t_last > b->t_last; });
  for (const augur::KEntry* e : held) {
    if (auto s = seen_event(e->event, cast, cards)) out.now.push_back(std::move(*s));
  }
  out.recent.assign(kept_.rbegin(), kept_.rend());
  return out;
}

}  // namespace en::core
