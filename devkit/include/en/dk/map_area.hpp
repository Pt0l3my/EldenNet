#pragma once
// What of a map sheet's tiles is map, and nothing outside it (the owner, 2026-12-22). The game's tiles hold more than
// the map: the dark ground that the base map and the expansion's lie on, a last strip of it in a corner of its own, and
// round the maps underground a black shade that darkens the map above them. Where the map ends was measured on the
// game's own tiles: a sheet's straight edge shows as a line of pixels a little see-through, and the shade is black and
// see-through and nothing else is.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "en/dk/fault.hpp"
#include "en/dk/paths.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// A sheet that is one straight piece: its edges in map units, which are pixels of level 0, from the top left of the
// sheet's frame of 41 by 41 tiles (WHY§62). They lie two units or so within the measured line.
struct MapArea {
  double left, top, right, bottom;
};
[[nodiscard]] std::optional<MapArea> map_area(std::uint32_t sheet) noexcept;

// Leaves of a tile's pixels (red, green, blue and alpha, `width` by `height` of them from the top left, of the whole
// tile) what is map, and makes that opaque: where two pieces of the map meet, the game's pixels are a little
// see-through. All else becomes nothing: four zeros. Gives how many pixels are map; 0 for a tile that lies outside.
// Faults: Unsupported, for a sheet or a level whose map nobody measured; Malformed, for pixels of another length.
[[nodiscard]] proto::Expected<std::size_t, Fault> keep_map(const TileName& tile, std::uint32_t width,
                                                           std::uint32_t height, std::span<std::uint8_t> pixels);

}  // namespace en::dk
