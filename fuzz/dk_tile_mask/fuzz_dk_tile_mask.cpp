// The devkit's reader of the tiles' masks (en/dk/tile_mask.hpp) over arbitrary text: what it takes is within the
// limits, and every tile's numbers are what six digits can say.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/tile_mask.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  constexpr en::dk::TileMaskLimits kLimits{.max_bytes = 4096, .max_tiles = 64};
  const auto masks = en::dk::read_tile_masks(std::as_bytes(std::span(data, size)), kLimits);
  if (!masks) return 0;
  if (size > kLimits.max_bytes || masks->tiles.size() > kLimits.max_tiles || masks->number > 999'999) std::abort();
  for (const en::dk::TileMask& t : masks->tiles) {
    if (t.level > 99 || t.column > 99 || t.row > 99) std::abort();
  }
  return 0;
}
