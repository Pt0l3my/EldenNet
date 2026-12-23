#pragma once
// The pieces a map is made of, one after the other: each model its placement file names, with the parts that place it.
#include <algorithm>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "en/dk/game_files.hpp"
#include "en/dk/land.hpp"
#include "en/dk/model.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/placement.hpp"
#include "en/dk/stop.hpp"

namespace en::dk::pieces {

inline constexpr std::uint32_t kPiece = 0;  // the placement file's type of a map's own piece

inline void refuse(PieceTally& tally, std::uint32_t& count, const Fault& fault) {
  ++count;
  if (!tally.fault) tally.fault = fault;
}

// Nothing when the map has no placement file: that is no fault of the map's, as most squares are sea.
inline std::optional<Placement> placement(const GameFiles& files, MapId map, PieceTally& tally) {
  const auto bytes = files.read(placement_path(map));
  if (!bytes) {
    if (bytes.error().kind != FaultKind::NotFound) refuse(tally, tally.maps_refused, bytes.error());
    return std::nullopt;
  }
  auto placement = read_placement(*bytes);
  if (!placement) {
    refuse(tally, tally.maps_refused, placement.error());
    return std::nullopt;
  }
  ++tally.maps;
  return std::move(*placement);
}

// Hands `take` each model of the map's own pieces that `wanted` says yes to by its name, with the parts that place it.
// False when it was stopped, by the token or by `take`.
template <class Wanted, class Take>
bool each(const GameFiles& files, MapId map, const Placement& placement, const StopToken& stop, PieceTally& tally,
          const Wanted& wanted, const Take& take) {
  std::vector<std::vector<const Placement::Part*>> parts(placement.models.size());
  for (const Placement::Part& p : placement.parts) {
    if (p.type == kPiece && p.model >= 0) parts[static_cast<std::size_t>(p.model)].push_back(&p);
  }
  for (std::size_t i = 0; i < placement.models.size(); ++i) {
    const Placement::Model& m = placement.models[i];
    if (m.type != kPiece || parts[i].empty() || !wanted(std::string_view(m.name))) continue;
    if (stop.stop()) return false;
    const auto path = piece_path(map, m.name);
    if (!path) {
      refuse(tally, tally.pieces_refused, Fault{FaultKind::Unsupported, i, 0, 0});
      continue;
    }
    const auto binder = files.read(*path);
    if (!binder) {
      refuse(tally, tally.pieces_refused, binder.error());
      continue;
    }
    const auto model = model_in(*binder);
    if (!model) {
      refuse(tally, tally.pieces_refused, model.error());
      continue;
    }
    ++tally.pieces;
    for (const Model::Mesh& mesh : model->meshes) {
      if (mesh.fault) refuse(tally, tally.meshes_refused, *mesh.fault);
    }
    if (!take(m, *model, std::span<const Placement::Part* const>(parts[i]))) return false;
  }
  return true;
}

// Where a part puts its model, from the middle of its map; none for a turned one, as which way a turn goes is not
// known, and for one whose numbers are none.
inline std::optional<Stand> stand(const Placement::Part& part) {
  if (!finite(part.position) || !finite(part.scale) || !finite(part.turn) || part.turn != Point{}) return std::nullopt;
  return Stand{static_cast<double>(part.position.x), static_cast<double>(part.position.y),
               static_cast<double>(part.position.z), part.scale};
}

}  // namespace en::dk::pieces
