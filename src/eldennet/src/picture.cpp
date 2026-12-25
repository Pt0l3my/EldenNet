// Tools › Game pictures' square (picture.hpp).
#include "en/shell/picture.hpp"

#include <algorithm>
#include <cstddef>

#include "en/overlay/devkit.hpp"

namespace en::shell {
namespace {

constexpr std::uint32_t kTile = 256;
constexpr std::uint32_t kSquare = overlay::kDevkitPicturePlaces[0] * kTile;
constexpr std::size_t kPixel = 4;

constexpr std::uint32_t half(std::uint32_t side, std::uint32_t times) noexcept {
  return times < 32 ? std::max(side >> times, 1u) : 1u;
}

}  // namespace

std::optional<PictureCut> picture_cut(const PictureSize& size, std::uint32_t level, std::uint32_t column,
                                      std::uint32_t row) noexcept {
  const std::uint32_t longer = std::max(size.width, size.height);
  if (size.width == 0 || size.height == 0 || size.levels == 0 || size.levels > 32) return std::nullopt;
  if (level >= overlay::kDevkitPicturePlaces.size()) return std::nullopt;
  const std::uint32_t places = overlay::kDevkitPicturePlaces[level];
  if (column >= places || row >= places) return std::nullopt;

  // The picture's size that the square's finest level would be; below 0 it is finer than the picture's own.
  int first = 0;
  while (half(longer, static_cast<std::uint32_t>(first)) > kSquare) ++first;
  if (first == 0) {
    while (longer <= (kSquare >> (1 - first))) --first;
  }
  const int wanted = first + static_cast<int>(level), last = static_cast<int>(size.levels) - 1;
  if (first > last) return std::nullopt;

  PictureCut cut;
  cut.finer = wanted < 0 ? -wanted : std::min(last - wanted, 0);
  cut.level = static_cast<std::uint32_t>(std::clamp(wanted, 0, last));
  if (cut.finer < 0) {  // coarser than the last of its sizes, which is one tile
    if (column != 0 || row != 0) return std::nullopt;
    return cut;
  }
  const std::uint64_t x = (std::uint64_t{column} * kTile) >> cut.finer, y = (std::uint64_t{row} * kTile) >> cut.finer;
  if (x >= half(size.width, cut.level) || y >= half(size.height, cut.level)) return std::nullopt;
  cut.column = static_cast<std::uint32_t>(x / kTile);
  cut.row = static_cast<std::uint32_t>(y / kTile);
  cut.left = static_cast<std::uint32_t>(x % kTile);
  cut.top = static_cast<std::uint32_t>(y % kTile);
  return cut;
}

std::vector<std::uint8_t> cut_picture(std::span<const std::uint8_t> pixels, const PictureCut& cut) {
  if (pixels.size() != std::size_t{kTile} * kTile * kPixel) return {};
  if (cut.finer == 0) return {pixels.begin(), pixels.end()};
  std::vector<std::uint8_t> out(pixels.size(), 0);  // clear where the reader's tile has ended
  const auto from = [&](std::uint32_t at, std::uint32_t start) {
    return start + (cut.finer > 0 ? at >> cut.finer : at << -cut.finer);
  };
  for (std::uint32_t y = 0; y < kTile; ++y) {
    const std::uint32_t row = from(y, cut.top);
    if (row >= kTile) break;
    for (std::uint32_t x = 0; x < kTile; ++x) {
      const std::uint32_t column = from(x, cut.left);
      if (column >= kTile) break;
      std::copy_n(pixels.begin() + static_cast<std::ptrdiff_t>((std::size_t{row} * kTile + column) * kPixel), kPixel,
                  out.begin() + static_cast<std::ptrdiff_t>((std::size_t{y} * kTile + x) * kPixel));
    }
  }
  return out;
}

}  // namespace en::shell
