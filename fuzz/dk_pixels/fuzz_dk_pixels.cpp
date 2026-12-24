// The devkit's packed pixels (en/dk/pixels.hpp): the first five bytes choose the format and the size, and the rest are
// the blocks. A result has the size asked for, and each of its pixels is its own block's. Made smaller, it has the size
// that gives, and no colour outside those it was made from. Cut to the map, each pixel is nothing or opaque. A tile of
// it is that part of the whole at the first level, and clear past the edge at each.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/map_area.hpp"
#include "en/dk/pixels.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 5) return 0;
  const auto bytes = std::as_bytes(std::span(data, size)).subspan(5);
  en::dk::Image image;
  image.format = static_cast<en::dk::PixelFormat>(data[0] % 11);
  image.width = data[1] | (data[2] & 3u) << 8;
  image.height = data[3] | (data[4] & 3u) << 8;
  image.pixels = bytes;
  const auto all = en::dk::to_rgba(image, {.max_bytes = 1u << 20});
  const bool bc1 = image.format == en::dk::PixelFormat::Bc1, bc7 = image.format == en::dk::PixelFormat::Bc7;
  if (!all) return 0;
  if ((!bc1 && !bc7) || all->size() != std::size_t{4} * image.width * image.height) std::abort();
  const std::size_t block = bc1 ? 8 : 16, across = (image.width + 3) / 4;
  if (across * ((image.height + 3) / 4) * block > bytes.size()) std::abort();
  if (all->empty()) return 0;
  const std::uint32_t by = 1u << (data[2] >> 6);  // 1, 2, 4 or 8
  const auto small = en::dk::shrink_rgba(*all, image.width, image.height, by);
  if (small.has_value() != (image.width % by == 0 && image.height % by == 0)) std::abort();
  if (small) {
    if (small->size() != all->size() / by / by) std::abort();
    if (*std::max_element(small->begin(), small->end()) > *std::max_element(all->begin(), all->end())) std::abort();
  }
  auto cut = *all;
  const auto byte = [](int v) { return static_cast<std::uint8_t>(v); };
  const en::dk::TileName tile{byte(data[2] >> 2 & 1 ? 1 : data[2] >> 3 & 1 ? 10 : 0), byte(data[4] >> 2 & 3),
                              byte(data[4] >> 4), data[1], 0};
  if (const auto map = en::dk::keep_map(tile, image.width, image.height, cut)) {
    std::size_t opaque = 0;
    for (std::size_t i = 0; i < cut.size(); i += 4) {
      const bool there = cut[i + 3] == 255 && std::equal(cut.begin() + static_cast<std::ptrdiff_t>(i),
                                                         cut.begin() + static_cast<std::ptrdiff_t>(i) + 3,
                                                         all->begin() + static_cast<std::ptrdiff_t>(i));
      if (!there && (cut[i] | cut[i + 1] | cut[i + 2] | cut[i + 3]) != 0) std::abort();
      opaque += there ? 1 : 0;
    }
    if (opaque != *map) std::abort();
  } else if (cut != *all) {
    std::abort();
  }
  constexpr std::uint32_t kSide = 16;
  for (const std::uint32_t level : {0u, 1u, 3u, 11u}) {
    const std::uint32_t width = std::max(image.width >> level, 1u), height = std::max(image.height >> level, 1u);
    const std::uint32_t column = (width - 1) / kSide, row = (height - 1) / kSide;  // the last, which has the edges
    if (en::dk::picture_tile(image, level, column + 1, row, kSide)) std::abort();
    const auto piece = en::dk::picture_tile(image, level, column, row, kSide);
    if (!piece || piece->pixels.size() != std::size_t{kSide} * kSide * 4) std::abort();
    std::uint32_t seen = 0;
    for (std::uint32_t y = 0; y < kSide; ++y) {
      for (std::uint32_t x = 0; x < kSide; ++x) {
        const std::uint8_t* const p = piece->pixels.data() + (std::size_t{y} * kSide + x) * 4;
        const std::uint32_t px = column * kSide + x, py = row * kSide + y;
        const bool there = px < width && py < height;
        if (!there && (p[0] | p[1] | p[2] | p[3]) != 0) std::abort();
        if (level == 0 && there && !std::equal(p, p + 4, all->data() + (std::size_t{py} * width + px) * 4)) {
          std::abort();
        }
        seen += p[3] != 0 ? 1 : 0;
      }
    }
    if (seen != piece->seen) std::abort();
  }
  // The corners and the middle.
  for (const std::uint32_t y : {0u, image.height / 2, image.height - 1}) {
    for (const std::uint32_t x : {0u, image.width / 2, image.width - 1}) {
      const auto from = bytes.subspan((y / 4 * across + x / 4) * block);
      en::dk::BlockPixels one;
      bc1 ? en::dk::read_bc1(from.first<8>(), one) : en::dk::read_bc7(from.first<16>(), one);
      if (!std::equal(one.begin() + 4 * (y % 4 * 4 + x % 4), one.begin() + 4 * (y % 4 * 4 + x % 4) + 4,
                      all->begin() + static_cast<std::ptrdiff_t>((std::size_t{y} * image.width + x) * 4))) {
        std::abort();
      }
    }
  }
  return 0;
}
