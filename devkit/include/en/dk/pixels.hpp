#pragma once
// The two packed formats of the game's pictures (0013 §12.3) as plain pixels, for whatever draws them: BC1 and BC7,
// each a block of 4 by 4 pixels after the other. Written from the formats' public descriptions, for correctness before
// speed.
//
// BC7 is exact: its description fixes every bit of the result. BC1's leaves the rounding open, so a colour here is the
// whole number nearest to the exact value; other decoders differ from it by a step or two.
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/texture.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// Red, green, blue and alpha of 16 pixels, row by row from the top left. Alpha is stored beside the colour, not worked
// into it.
using BlockPixels = std::array<std::uint8_t, 64>;

void read_bc1(std::span<const std::byte, 8> block, BlockPixels& out) noexcept;
// A block of the reserved mode is all zero, as the description asks.
void read_bc7(std::span<const std::byte, 16> block, BlockPixels& out) noexcept;

struct PixelLimits {
  std::uint64_t max_bytes = 64ull << 20;  // of the result
};
// The image's first level as red, green, blue and alpha, a byte each, row by row from the top, without gaps. Faults:
// Unsupported, for any other format; TooLarge; Malformed, for an image that holds less than its size says.
[[nodiscard]] proto::Expected<std::vector<std::uint8_t>, Fault> to_rgba(const Image& image,
                                                                        const PixelLimits& limits = {});

// A piece of the image's first level, by its first column and row. Whole blocks are read, whatever it takes of them.
struct PixelArea {
  std::uint32_t x = 0, y = 0, width = 0, height = 0;
};
// As to_rgba, that piece alone. Malformed also when it reaches over the image's edge.
[[nodiscard]] proto::Expected<std::vector<std::uint8_t>, Fault> to_rgba(const Image& image, const PixelArea& area,
                                                                        const PixelLimits& limits = {});

struct PictureTile {
  std::uint32_t seen = 0;            // pixels that aren't wholly clear
  std::vector<std::uint8_t> pixels;  // `side` by `side`, as to_rgba's; what lies past the image's edge is clear
};
// One tile of a picture as it is at `level`, which has sides 2^level times shorter, rounded down but never 0, for
// whoever shows a large one piece by piece. It is the level that the image holds itself, or else one made from the
// smallest it does hold: each pixel is the mean of those it stands for, a colour counted by its alpha, and the last of
// a row or a column stands for the odd ones at the edge as well. No more is unpacked than the tile needs, a strip at a
// time.
// Faults: those of to_rgba; Malformed, for a tile past the edge, or a level above 31.
[[nodiscard]] proto::Expected<PictureTile, Fault> picture_tile(const Image& image, std::uint32_t level,
                                                               std::uint32_t column, std::uint32_t row,
                                                               std::uint32_t side);

// The same picture `by` times smaller each way: every pixel the mean of `by` times `by`, a colour counted by its alpha,
// so that what can't be seen doesn't darken an edge. Faults: Malformed, when `by` is 0 or doesn't divide both sides, or
// `pixels` is of another length.
[[nodiscard]] proto::Expected<std::vector<std::uint8_t>, Fault> shrink_rgba(std::span<const std::uint8_t> pixels,
                                                                            std::uint32_t width, std::uint32_t height,
                                                                            std::uint32_t by);

}  // namespace en::dk
