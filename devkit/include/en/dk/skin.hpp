#pragma once
// The colours of one picture at any place in it, for whoever draws something that wears it (0013 §19.8). A picture may
// hold sixteen million pixels, and a view of a whole model needs its small copies alone: so it is unpacked a patch at a
// time, where it is looked at.
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "en/dk/model.hpp"
#include "en/dk/texture.hpp"

namespace en::dk {

class Skin {
 public:
  static constexpr std::uint32_t kPatch = 64;  // pixels a side

  // The image's bytes must stay where they are. One in another form than BC1 or BC7, or without a pixel, has no levels.
  explicit Skin(const Image& image);

  [[nodiscard]] std::uint32_t levels() const noexcept { return static_cast<std::uint32_t>(levels_.size()); }
  [[nodiscard]] std::uint32_t width() const noexcept { return levels_.empty() ? 0 : levels_.front().image.width; }
  [[nodiscard]] std::uint32_t height() const noexcept { return levels_.empty() ? 0 : levels_.front().image.height; }

  struct Colour {
    std::array<float, 3> colour{};  // red, green and blue, 0 to 255
    float alpha = 0;                // likewise
  };
  // Between the four pixels around the spot, each colour by its alpha, or alike where all are clear. Past an edge the
  // picture begins again. `level` is
  // the last one for any that is higher. Each pixel unpacked costs one of `work`: false when it is used up, or when
  // there is no level.
  [[nodiscard]] bool at(std::uint32_t level, Spot spot, std::uint64_t& work, Colour& out);

  [[nodiscard]] std::uint64_t bytes() const noexcept { return bytes_; }  // unpacked so far
  void let_go() noexcept;                                                // of all that is unpacked

 private:
  struct Level {
    Image image;
    std::uint32_t across = 0;                         // patches in a row
    std::vector<std::vector<std::uint8_t>> patches;  // red, green, blue and alpha; empty until it is looked at
  };
  const std::uint8_t* pixel(Level& level, std::uint32_t x, std::uint32_t y, std::uint64_t& work);

  std::vector<Level> levels_;
  std::uint64_t bytes_ = 0;
};

}  // namespace en::dk
