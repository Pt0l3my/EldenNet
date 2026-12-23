#include "en/dk/map_area.hpp"

#include <algorithm>
#include <array>
#include <vector>

namespace en::dk {
namespace {

constexpr double kSide = 256;  // a tile's side in its level's own pixels

struct Level {
  std::uint32_t rows;  // of the level's frame; a tile's row counts from below
  double scale;        // of its pixels to a map unit (WHY§76)
};
constexpr std::array<Level, 3> kLevels = {{{41, 1.0}, {31, 0.74857}, {9, 0.19875}}};

constexpr std::uint32_t kBase = 0, kUnderground = 1, kExpansion = 10;

// The shade round the maps underground is black at an alpha of about 184. Its edge with the drawing is two pixels wide.
constexpr std::uint8_t kBlack = 8, kThin = 230;
// A few such pixels alone are a flaw in the drawing, where two pieces meet: this many of a tile's, one in so many.
constexpr std::size_t kSpeck = 4096;

constexpr std::uint8_t kOutside = 1, kLookedAt = 2;

// Marks the shade: what is black and see-through, less the specks.
std::vector<std::uint8_t> shade(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> pixels) {
  const std::size_t all = std::size_t{width} * height, least = all / kSpeck;
  std::vector<std::uint8_t> mark(all);
  for (std::size_t i = 0; i < all; ++i) {
    const std::uint8_t* const p = pixels.data() + i * 4;
    mark[i] = p[3] < kThin && std::max({p[0], p[1], p[2]}) <= kBlack ? kOutside : 0;
  }
  std::vector<std::size_t> joined;  // one patch, each pixel of it once
  for (std::size_t from = 0; from < all; ++from) {
    if (mark[from] != kOutside) continue;
    joined.assign(1, from);
    mark[from] = kLookedAt;
    for (std::size_t next = 0; next < joined.size(); ++next) {
      const std::size_t at = joined[next], x = at % width;
      const auto look = [&](bool there, std::size_t beside) {
        if (!there || mark[beside] != kOutside) return;
        mark[beside] = kLookedAt;
        joined.push_back(beside);
      };
      look(x > 0, at - 1), look(x + 1 < width, at + 1), look(at >= width, at - width);
      look(at + width < all, at + width);
    }
    if (joined.size() <= least) {
      for (const std::size_t i : joined) mark[i] = 0;
    }
  }
  return mark;
}

}  // namespace

std::optional<MapArea> map_area(std::uint32_t sheet) noexcept {
  if (sheet == kBase) return MapArea{0, 0, 9641, 9114};
  if (sheet == kExpansion) return MapArea{3037, 1870, 7909, 7799};
  return std::nullopt;
}

proto::Expected<std::size_t, Fault> keep_map(const TileName& tile, std::uint32_t width, std::uint32_t height,
                                             std::span<std::uint8_t> pixels) {
  const std::size_t all = std::size_t{width} * height;
  if (pixels.size() % 4 != 0 || pixels.size() / 4 != all) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, pixels.size(), all}};
  }
  const auto area = map_area(tile.sheet);
  if ((!area && tile.sheet != kUnderground) || tile.level >= kLevels.size() || tile.row >= kLevels[tile.level].rows) {
    return proto::Unexpected{Fault{FaultKind::Unsupported, 0, tile.sheet, tile.level}};
  }
  std::vector<std::uint8_t> outside;
  if (area) {
    // The middle of each pixel, in map units.
    const Level& level = kLevels[tile.level];
    const auto within = [&](std::uint32_t tiles, std::uint32_t pixel, std::uint32_t side, double from, double to) {
      const double at = (tiles + (pixel + 0.5) / side) * kSide / level.scale;
      return at >= from && at < to;
    };
    std::vector<std::uint8_t> across(width);
    for (std::uint32_t x = 0; x < width; ++x) across[x] = !within(tile.column, x, width, area->left, area->right);
    outside.reserve(all);
    for (std::uint32_t y = 0; y < height; ++y) {
      if (within(level.rows - 1 - tile.row, y, height, area->top, area->bottom)) {
        outside.insert(outside.end(), across.begin(), across.end());
      } else {
        outside.insert(outside.end(), width, kOutside);
      }
    }
  } else {
    outside = shade(width, height, pixels);
  }
  std::size_t map = 0;
  for (std::size_t i = 0; i < all; ++i) {
    std::uint8_t* const p = pixels.data() + i * 4;
    if (outside[i] != 0) {
      std::fill_n(p, 4, std::uint8_t{0});
    } else {
      p[3] = 255, ++map;
    }
  }
  return map;
}

}  // namespace en::dk
