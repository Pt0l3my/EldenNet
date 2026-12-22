// The player's own characters as the profile editor lists them (own_list.hpp; NPC §4.7; S15.1.c).
#include "en/core/own_list.hpp"

#include <algorithm>
#include <map>
#include <optional>

#include "en/core/identity.hpp"
#include "en/core/profile.hpp"

namespace en::core {

namespace {

// Whether a record binds one met so: every number of its own that is not 0 agrees (identity.hpp).
bool binds(const SeenRecord& r, const SeenRecord& met) {
  const auto agree = [](std::uint32_t a, std::uint32_t b) { return a == 0 || a == b; };
  return agree(r.param, met.param) && agree(r.name_id, met.name_id) && agree(r.entity, met.entity) &&
         agree(r.bar, met.bar);
}

}  // namespace

std::vector<OwnListed> own_list(std::span<const ContentFile> files, std::span<const MetPerson> met,
                                const Directory& directory) {
  std::map<std::string, OwnListed> by_id;
  std::map<std::string, std::vector<SeenRecord>> kept;  // each file's own records
  for (const ContentFile& f : files) {  // the last of a path wins, as the load takes it
    if (f.origin != ContentOrigin::Override) continue;
    const std::optional<LayerTarget> t = layer_target(f.path);
    if (!t || t->of != LayerOf::Own) continue;
    std::vector<LayerFinding> ignored;
    const std::optional<PersonaLayer> l = read_layer(f, ignored);
    OwnListed& row = by_id[t->id];
    row.id = t->id;
    row.written = true;
    row.seen = l ? l->seen : std::vector<SeenRecord>{};
    kept[t->id] = row.seen;
  }
  for (const MetPerson& m : met) {
    if (m.seen.foe || m.seen.bar != 0 || m.seen.param == 0) continue;
    if (m.persona) {
      const Persona& p = directory.persona(*m.persona);
      if (!p.character || !p.character->own) continue;  // EldenNet's own speaks for them
    }
    const SeenRecord seen{m.seen.param, m.seen.name_id, m.seen.entity, m.seen.bar};
    const std::string id = own_id(seen);
    OwnListed& row = by_id[id];
    row.id = id;
    row.met = true;
    if (row.name.empty()) row.name = m.name;
    if (row.written) {
      const std::vector<SeenRecord>& own = kept[id];
      if (std::any_of(own.begin(), own.end(), [&](const SeenRecord& r) { return binds(r, seen); })) continue;
      row.again = true;
    }
    if (std::find(row.seen.begin(), row.seen.end(), seen) == row.seen.end() && row.seen.size() < kOwnSeenMax) {
      row.seen.push_back(seen);
    }
  }
  std::vector<OwnListed> out;
  for (auto& [id, row] : by_id) out.push_back(std::move(row));
  return out;
}

}  // namespace en::core
