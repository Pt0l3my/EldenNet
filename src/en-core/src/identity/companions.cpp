// The companions with no body (companions.hpp; O242).
#include "en/core/companions.hpp"

#include <algorithm>
#include <limits>

namespace en::core {

bool companion_on(const Presence& p, const Features& f) noexcept {
  switch (p.off_by) {
    case Presence::Switch::AtGraces: return f.at_graces;
    case Presence::Switch::InDoll: return f.in_doll;
    case Presence::Switch::InAshes: return f.in_ashes;
    case Presence::Switch::InStone: return f.in_stone;
  }
  return false;
}

std::vector<augur::PersonaId> travelling(const Directory& cast, const StageOf& stage_of, std::string_view region,
                                         const Features& f) {
  std::vector<augur::PersonaId> out;
  for (std::size_t i = 0; i < cast.size(); ++i) {
    const Persona& p = cast.persona(i);
    if (!p.presence || !companion_on(*p.presence, f) || !p.presence->at(p, stage_of(i))) continue;
    const std::vector<std::string>& out_of = p.presence->not_in;
    if (!region.empty() && std::find(out_of.begin(), out_of.end(), region) != out_of.end()) continue;
    out.push_back(augur::PersonaId{static_cast<std::uint32_t>(i)});
  }
  return out;
}

void place_companions(proto::WorldSnapshot& s, const Directory& cast, std::span<const augur::PersonaId> with) {
  if (!s.player || s.player->dead) return;
  for (const augur::PersonaId id : with) {
    if (id.index >= cast.size() || !cast.persona(id.index).presence) continue;
    const bool bodied = std::any_of(s.chars.begin(), s.chars.end(), [&](const proto::Chr& c) {
      const auto b = cast.index().resolve(c);
      return b && b->persona == id.index;
    });
    if (bodied) continue;
    proto::Chr c;
    c.handle = companion_handle(id.index);
    c.hp = proto::Meter{1, 1};
    c.block = s.player->block;
    c.pos = s.player->pos;
    c.bearing_deg = std::numeric_limits<float>::quiet_NaN();
    if (cast.persona(id.index).presence->by == Presence::By::Grace) {
      if (!s.place || !s.place->grace) continue;
      c.pos = s.place->grace->pos;
      c.dist_m = s.place->grace->m;
      c.bearing_deg = s.place->grace->bearing_deg;
    }
    if (s.chars.try_push_back(c)) continue;
    for (std::size_t i = s.chars.size(); i-- > 0;) {  // a full list: the farthest who has a body
      if (companion_of(s.chars[i].handle)) continue;
      s.chars[i] = c;
      break;
    }
  }
}

}  // namespace en::core
