#include "en/gal/place_rows.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace en::gal {

std::optional<float> place_distance(const PlaceRow& row, std::uint32_t map, const std::array<float, 3>& pos,
                                    int squares) noexcept {
  const int area = static_cast<int>(map >> 24), east = static_cast<int>(map >> 16 & 0xFF), north = static_cast<int>(map >> 8 & 0xFF);
  const int x = row.east - east, z = row.north - north;
  if (row.area != area) return std::nullopt;
  if (x != 0 || z != 0) {
    // Elsewhere than in the open country the third byte is nothing, and another second byte is another map.
    if (row.north == 0 || north == 0 || std::abs(x) > squares || std::abs(z) > squares) return std::nullopt;
  }
  const float dx = row.pos[0] + kPlaceSquare * static_cast<float>(x) - pos[0];
  const float dy = row.pos[1] - pos[1];
  const float dz = row.pos[2] + kPlaceSquare * static_cast<float>(z) - pos[2];
  const float far = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (!std::isfinite(far)) return std::nullopt;
  return far;
}

namespace {

// The nearest rows of one table with a name and a flag, and the first of them whose flag is set.
std::optional<NearPlace> nearest_of(std::span<const PlaceRow> rows, PlaceKind kind, std::uint32_t map,
                                    const std::array<float, 3>& pos, PlaceFlags& flags, float reach) {
  struct Near {
    float far = 0;
    const PlaceRow* row = nullptr;
  };
  std::array<Near, kPlaceFlagsAsked> near{};
  std::size_t n = 0;
  for (const PlaceRow& row : rows) {
    if (row.name <= 0 || row.flag == 0) continue;
    const auto far = place_distance(row, map, pos);
    if (!far || *far > reach) continue;
    std::size_t at = n;
    while (at > 0 && *far < near[at - 1].far) --at;
    if (at == near.size()) continue;
    n = std::min(n + 1, near.size());
    for (std::size_t k = n - 1; k > at; --k) near[k] = near[k - 1];
    near[at] = {*far, &row};
  }
  for (std::size_t k = 0; k < n; ++k) {
    if (flags.set(near[k].row->flag).value_or(false)) return NearPlace{kind, near[k].row->name, near[k].far};
  }
  return std::nullopt;
}

}  // namespace

std::optional<NearPlace> nearest_place(std::span<const PlaceRow> points, std::span<const PlaceRow> graces, std::uint32_t map,
                                       const std::array<float, 3>& pos, PlaceFlags& flags, float reach) {
  if (const auto point = nearest_of(points, PlaceKind::Point, map, pos, flags, reach)) return point;
  return nearest_of(graces, PlaceKind::Grace, map, pos, flags, reach);
}

std::optional<NearArea> nearest_area(std::span<const PlaceRow> graces, std::uint32_t map,
                                     const std::array<float, 3>& pos) noexcept {
  std::optional<NearArea> out;
  for (const PlaceRow& row : graces) {
    if (row.area_name <= 0) continue;
    const auto far = place_distance(row, map, pos, 0xFF);
    if (far && (!out || *far < out->metres)) out = NearArea{row.area_name, *far};
  }
  return out;
}

}  // namespace en::gal
