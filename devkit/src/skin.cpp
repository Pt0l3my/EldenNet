#include "en/dk/skin.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "en/dk/pixels.hpp"

namespace en::dk {

Skin::Skin(const Image& image) {
  if (image.format != PixelFormat::Bc1 && image.format != PixelFormat::Bc7) return;
  for (std::uint32_t i = 0; i < std::min(image.levels, 32u); ++i) {
    const Image own = level_of(image, i);
    if (own.width == 0 || own.height == 0 || own.pixels.empty()) return;
    const std::uint32_t across = (own.width - 1) / kPatch + 1, down = (own.height - 1) / kPatch + 1;
    levels_.push_back({own, across, std::vector<std::vector<std::uint8_t>>(std::size_t{across} * down)});
  }
}

void Skin::let_go() noexcept {
  for (Level& level : levels_) {
    for (auto& patch : level.patches) patch = {};
  }
  bytes_ = 0;
}

const std::uint8_t* Skin::pixel(Level& level, std::uint32_t x, std::uint32_t y, std::uint64_t& work) {
  const std::uint32_t column = x / kPatch, row = y / kPatch;
  auto& patch = level.patches[std::size_t{row} * level.across + column];
  const std::uint32_t wide = std::min(kPatch, level.image.width - column * kPatch);
  if (patch.empty()) {
    const std::uint32_t high = std::min(kPatch, level.image.height - row * kPatch);
    const std::uint64_t cost = std::uint64_t{wide} * high;
    if (cost > work) {
      work = 0;
      return nullptr;
    }
    work -= cost;
    auto pixels = to_rgba(level.image, PixelArea{column * kPatch, row * kPatch, wide, high});
    if (!pixels) {
      work = 0;
      return nullptr;
    }
    patch = std::move(*pixels);
    bytes_ += patch.size();
  }
  return patch.data() + 4 * (std::size_t{y % kPatch} * wide + x % kPatch);
}

bool Skin::at(std::uint32_t level, Spot spot, std::uint64_t& work, Colour& out) {
  if (levels_.empty()) return false;
  Level& from = levels_[std::min<std::size_t>(level, levels_.size() - 1)];
  // Where the spot lies between the middles of two pixels, and which two.
  struct Between {
    std::uint32_t first = 0, second = 0;
    float share = 0;  // of the second
  };
  const auto between = [](float where, std::uint32_t side) {
    double at = double{where} - std::floor(double{where});
    if (!(at >= 0 && at < 1)) at = 0;  // for what is no number as well
    at = at * side - 0.5;
    const double low = std::floor(at);
    const auto first = static_cast<std::int64_t>(low);
    return Between{static_cast<std::uint32_t>(first < 0 ? first + side : first),
                   static_cast<std::uint32_t>(first + 1 >= side ? 0 : first + 1), static_cast<float>(at - low)};
  };
  const Between x = between(spot.across, from.image.width), y = between(spot.down, from.image.height);
  out = {};
  std::array<float, 3> clear{};
  for (int i = 0; i < 4; ++i) {
    const std::uint8_t* const p = pixel(from, i % 2 == 0 ? x.first : x.second, i < 2 ? y.first : y.second, work);
    if (p == nullptr) return false;
    const float part = (i % 2 == 0 ? 1 - x.share : x.share) * (i < 2 ? 1 - y.share : y.share);
    const float share = part * static_cast<float>(p[3]);
    for (std::size_t c = 0; c < 3; ++c) {
      out.colour[c] += share * static_cast<float>(p[c]);
      clear[c] += part * static_cast<float>(p[c]);
    }
    out.alpha += share;
  }
  if (out.alpha > 0) {
    for (float& c : out.colour) c /= out.alpha;
  } else {
    out.colour = clear;
  }
  return true;
}

}  // namespace en::dk
