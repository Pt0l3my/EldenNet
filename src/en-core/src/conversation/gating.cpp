// The gates (conversation.hpp; NPC §5.3, §5.4; ARCH §6.8): safe_context and conversable, each the first clause that
// fails in the design's order.
#include <array>

#include "en/core/conversation.hpp"

namespace en::core {

const char* to_string(NotConversable v) noexcept {
  constexpr std::array<const char*, 10> kNames = {"dead",    "asleep",     "muted", "stage",      "hostile",
                                                  "recently_attacked", "native_talk", "busy", "unavailable", "away"};
  const auto i = static_cast<std::size_t>(v);
  return i < kNames.size() ? kNames[i] : "unavailable";
}

const char* to_string(Unsafe v) noexcept {
  constexpr std::array<const char*, 6> kNames = {"not_active", "player", "boss", "combat", "hostiles", "menu"};
  const auto i = static_cast<std::size_t>(v);
  return i < kNames.size() ? kNames[i] : "not_active";
}

std::optional<Unsafe> safe_context(const Surroundings& w) noexcept {
  if (!w.active) return Unsafe::NotActive;  // below L3, dormant, loading or out of a world
  if (w.player_dead || w.riding) return Unsafe::Player;
  if (w.boss) return Unsafe::Boss;
  if (w.combat) return Unsafe::Combat;  // never waived
  if (!w.sheltered) {                   // sheltered waives only the distance checks
    if (w.engaged_hostile_m <= 25.0f) return Unsafe::Hostiles;
    if (w.hostile_m <= 12.0f) return Unsafe::Hostiles;
    if (!w.caps_combat && w.hostile_m <= 25.0f) return Unsafe::Hostiles;  // stricter without the combat group
  }
  if (w.menu || w.banner) return Unsafe::Menu;  // §5.8 before S3; an open box ignores the banner (O108)
  return std::nullopt;
}

std::optional<Unsafe> callout_context(const Surroundings& w) noexcept {
  if (!w.active) return Unsafe::NotActive;
  if (w.player_dead || w.riding) return Unsafe::Player;
  if (w.boss) return Unsafe::Boss;
  if (w.combat) return Unsafe::Combat;
  if (w.engaged_hostile_m <= 25.0f) return Unsafe::Hostiles;
  if (w.hostile_m <= 10.0f) return Unsafe::Hostiles;                    // J1 #18: the one called to included
  if (!w.caps_combat && w.hostile_m <= 25.0f) return Unsafe::Hostiles;  // stricter without the combat group
  if (w.menu || w.banner) return Unsafe::Menu;
  return std::nullopt;
}

std::optional<NotConversable> conversable(const PartnerFacts& p, const Surroundings& w, Mono now) noexcept {
  if (p.persona == nullptr || p.chr == nullptr) return NotConversable::Unavailable;
  if (p.chr->dead) return NotConversable::Dead;
  const Conscious state = p.persona->state_at(p.stage);
  if (state == Conscious::Asleep || state == Conscious::Senseless) return NotConversable::Asleep;  // unknown talks
  if (p.muted) return NotConversable::Muted;
  if (p.persona->chat_at(p.stage) != ChatMode::Allowed) return NotConversable::Stage;
  // O219: a stage that stands in a region the Tarnished is known not to stand in has nothing to say there until the
  // game's own talk moves it; `here` stands wherever they are. Unless a later stage, whose flag can't be read yet, has
  // the persona on this ground: it may be at that one, and no talk of the game would ever move the stage EldenNet reads.
  // In the open world the region is the nearest site of grace's, so a stage in a neighbour's is not away either.
  if (!p.companion && p.persona->away_at(p.stage, w.region, w.beside) && !p.persona->may_stand_in(w.region, p.unread, w.beside)) {
    return NotConversable::Away;
  }
  if (p.hostile) return NotConversable::Hostile;  // the +1/+2/+3 bits wait for the catalogue
  if (p.attacked_at && now - *p.attacked_at < ConversationTimes::kAttackedMs) return NotConversable::RecentlyAttacked;
  if (w.native) return NotConversable::NativeTalk;  // before S3 the observer cannot tell how near: any native talk
  if (p.summon || p.holds_boss_bar) return NotConversable::Busy;
  if (!w.caps_conversation) return NotConversable::Unavailable;
  return std::nullopt;
}

}  // namespace en::core
