#pragma once
// Tools › Game pictures' square (en-overlay's devkit.hpp; proposal 0013 §19): where a picture of the game's lies on the
// map that shows it, and how one of the map's tiles is made from one of the reader's.
//
// - The square has 4,096 pixels a side, and levels of half the size each, down to one tile. The picture lies in its top
//   left corner at the level where its longer side just fits, so that it fills the view whatever its size.
// - From that level on the picture's own smaller sizes are the square's, tile for tile. Finer than it, each pixel is
//   repeated with hard edges, so that an icon's own pixels can be seen; nothing between two pixels is made up.
// - A picture larger than the square is shown from the first of its sizes that fits.
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace en::shell {

struct PictureSize {
  std::uint32_t width = 0, height = 0;
  std::uint32_t levels = 0;  // each half the one before, rounded down and 1 at least; the last one fits in a tile
};

struct PictureCut {
  std::uint32_t level = 0, column = 0, row = 0;  // of the reader's tile
  int finer = 0;  // each pixel of it 2^finer times; below 0: one of 2^-finer of them
  std::uint32_t left = 0, top = 0;  // the first of its pixels that is wanted
  friend bool operator==(const PictureCut&, const PictureCut&) = default;
};

// The reader's tile that a tile of the square is made from; none where the picture isn't.
[[nodiscard]] std::optional<PictureCut> picture_cut(const PictureSize& size, std::uint32_t level, std::uint32_t column,
                                                    std::uint32_t row) noexcept;

// The square's tile, from the pixels of the reader's: 256 by 256 of four bytes, both; empty for another length.
[[nodiscard]] std::vector<std::uint8_t> cut_picture(std::span<const std::uint8_t> pixels, const PictureCut& cut);

}  // namespace en::shell
