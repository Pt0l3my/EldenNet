// The turn's situation for the pick (situation.hpp; proposal 0010 §2.2, §2.3).
#include "en/core/situation.hpp"

#include <algorithm>
#include <array>
#include <variant>

#include <nlohmann/json.hpp>

#include "en/augur/words.hpp"  // to_string(BossOutcome)
#include "en/core/companions.hpp"

namespace en::core {

namespace {

// The kinds a speaker perceives of the world (augur's catalogue, events.hpp). Left out: the talk (PlayerSaid, NpcSaid,
// the callouts, a conversation's start and end, native talk and its lines, a thought), stages and flags, the combat's
// every blow and heal (Struck, LowHp, Healed, CritLanded, a status's end or burst), rests' ends, idling, the autonomy
// tick, and the engine's own bookkeeping (loading, the title, the journey, the gate, the groups, the ladder and the
// decisions).
constexpr std::array<std::string_view, 19> kPerceived = {
    "PlaceEntered", "GraceRested", "GraceLit", "BossFightStarted", "BossFightEnded", "PersonaSeen",
    "PersonaApproached", "PersonaAttacked", "PersonaDied", "FoughtBeside", "PlayerDied", "MountChanged",
    "Engaged", "Disengaged", "AllyDied", "KilledNear", "FoeKilled", "StatusStarted", "CameNear",
};

std::string situation_actor(const std::optional<augur::ActorRef>& a, const Directory& cast) {
  if (!a) return {};
  std::string key = actor_key(*a, cast);
  return key == "mute" ? std::string() : key;
}

}  // namespace

std::string actor_key(const augur::ActorRef& a, const Directory& cast) {
  switch (a.kind) {
    case augur::ActorRef::Kind::Player:
      return "player";
    case augur::ActorRef::Kind::Persona:
      return a.id < cast.size() ? "persona:" + cast.persona(a.id).id : "mute";
    case augur::ActorRef::Kind::Card:
      return "card:" + std::to_string(a.id) + "/" + std::to_string(a.variant);
    case augur::ActorRef::Kind::Mute:
      return "mute";
  }
  return "mute";
}

std::vector<std::int32_t> stored_bars(std::string_view payload) {
  std::vector<std::int32_t> bars;
  const nlohmann::json p = nlohmann::json::parse(payload, nullptr, false);
  if (!p.is_object() || !p.contains("bars") || !p["bars"].is_array()) return bars;
  for (const nlohmann::json& b : p["bars"]) {
    if (b.is_number_integer() && b.get<std::int64_t>() > 0 && b.get<std::int64_t>() <= 2147483647) {
      bars.push_back(b.get<std::int32_t>());
    }
  }
  return bars;
}

bool perceived_kind(std::string_view kind) noexcept {
  return std::find(kPerceived.begin(), kPerceived.end(), kind) != kPerceived.end();
}

void RecentEvents::forget(std::size_t persona) {
  for (Kept& k : kept_) std::erase(k.perceivers, static_cast<std::uint32_t>(persona));
}

void RecentEvents::note(const augur::Event& e, const Directory& cast) {
  if (e.event_class == augur::Class::T) return;
  const std::string_view kind = augur::kind_name(e.kind);
  if (!perceived_kind(kind)) return;
  Kept k;
  // Who perceived it, asked of augur persona by persona: the core never reads an event's audience rows (MEM §1.3).
  for (std::size_t p = 0; p < cast.size(); ++p) {
    if (augur::visible_to(e, augur::PersonaId{static_cast<std::uint32_t>(p)})) {
      k.perceivers.push_back(static_cast<std::uint32_t>(p));
    }
  }
  if (k.perceivers.empty()) return;
  k.event.kind = std::string(kind);
  k.event.subject = situation_actor(e.subject, cast);
  k.event.object = situation_actor(e.object, cast);
  k.event.place = e.place.place_id.value_or(0);
  // A boss fight: the bars' name ids (proposal 0010 §2.3; the knowledge model maps each to its boss once S6 verifies
  // them), and how it ended.
  const auto bars = [&](const auto& list) {
    for (const augur::BossRef& b : list) {
      if (b.name_id != 0) k.event.bosses.push_back(b.name_id);
    }
  };
  if (const auto* begun = std::get_if<augur::BossFightStarted>(&e.kind)) bars(begun->bars);
  if (const auto* ended = std::get_if<augur::BossFightEnded>(&e.kind)) {
    bars(ended->bars);
    k.event.outcome = augur::to_string(ended->outcome);
  }
  k.at = e.t_mono_ms;
  kept_.push_back(std::move(k));
  while (kept_.size() > kRecentKept) kept_.pop_front();
}

std::vector<SituationEvent> RecentEvents::of(std::size_t persona, Mono now) const {
  std::vector<SituationEvent> out;
  for (auto it = kept_.rbegin(); it != kept_.rend() && out.size() < kRecentMax; ++it) {
    if (it->at > now || now - it->at > kRecentWindowMs) continue;
    if (std::find(it->perceivers.begin(), it->perceivers.end(), persona) == it->perceivers.end()) continue;
    if (std::find(out.begin(), out.end(), it->event) != out.end()) continue;
    out.push_back(it->event);
  }
  return out;
}

TurnSituation situation_of(const proto::WorldSnapshot* snap, const Directory& cast, std::size_t speaker,
                           const RecentEvents* recent, Mono now) {
  TurnSituation s;
  if (snap != nullptr) {
    if (snap->place) {
      s.place = snap->place->place_id.value_or(0);
      s.region = std::string(snap->place->region.view());
    }
    for (const proto::Chr& c : snap->chars) {  // nearest first
      if (s.nearby.size() >= kNearMax) break;
      if (c.dist_m > kNearM || c.dead || (snap->player && c.handle == snap->player->handle)) continue;
      if (companion_of(c.handle)) continue;  // no one but the Tarnished knows of a companion with no body
      const auto b = cast.index().resolve(c);
      if (!b || b->persona == speaker || b->persona >= cast.size()) continue;
      const std::string& id = cast.persona(b->persona).id;
      if (std::find(s.nearby.begin(), s.nearby.end(), id) == s.nearby.end()) s.nearby.push_back(id);
    }
  }
  if (recent != nullptr) s.recent = recent->of(speaker, now);
  return s;
}

}  // namespace en::core
