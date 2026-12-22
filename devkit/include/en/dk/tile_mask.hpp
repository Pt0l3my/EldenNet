#pragma once
// Which pieces of the map touch each of its tiles: a sheet's mask file, a short XML list (WHY§73, read on the owner's
// PC). A tile of the first three levels is drawn in the variant whose code is its mask without the pieces the player
// hasn't found.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct TileMaskLimits {
  std::uint32_t max_bytes = 1u << 20;
  std::uint32_t max_tiles = 20'000;
};

struct TileMask {
  std::uint8_t level = 0, column = 0, row = 0;  // the row counted from below (WHY§62)
  bool exists = false;
  std::uint32_t pieces = 0;  // one bit each
};
struct TileMasks {
  std::uint32_t number = 0;     // the list's own; which sheet it is for, the file's name says (paths.hpp)
  std::vector<TileMask> tiles;  // as the file orders them
};

// Any other element, attribute or text is refused: Unsupported. Also Malformed and TooLarge.
[[nodiscard]] proto::Expected<TileMasks, Fault> read_tile_masks(std::span<const std::byte> file,
                                                                const TileMaskLimits& limits = {});

}  // namespace en::dk
