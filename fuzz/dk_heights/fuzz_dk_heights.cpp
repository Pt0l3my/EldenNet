// The ground's heights and the caves' floors (en/dk/heights.hpp, en/dk/caves.hpp) over triangles and places of any
// numbers: a sample is some triangle's or none, a cave's floor lies within what was given, and the limits hold.
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "en/dk/caves.hpp"
#include "en/dk/heights.hpp"

namespace {

// Numbers out of the input: near ones for the most part, and now and then one of any kind.
class Numbers {
 public:
  Numbers(const std::uint8_t* data, std::size_t size) noexcept : data_(data), left_(size) {}
  [[nodiscard]] std::size_t left() const noexcept { return left_; }
  std::uint8_t byte() noexcept { return left_ == 0 ? std::uint8_t{0} : (--left_, *data_++); }
  float number() noexcept {
    const std::uint8_t kind = byte();
    if (kind < 240) return static_cast<float>(static_cast<int>(kind) - 120) + static_cast<float>(byte()) / 256;
    std::uint32_t bits = 0;
    for (int i = 0; i < 4; ++i) bits = bits << 8 | byte();
    return std::bit_cast<float>(bits);
  }
  en::dk::Point point() noexcept { return {number(), number(), number()}; }

 private:
  const std::uint8_t* data_;
  std::size_t left_;
};

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  using namespace en::dk;
  Numbers in(data, size);
  const std::uint8_t what = in.byte();
  // For the evening out: a small grid with some level boxes on it, which is what a sea is made of.
  std::uint32_t side = 0;
  std::vector<std::int16_t> grid;
  if ((what & 32) != 0) {
    side = in.byte() % 200 + 1;
    grid.assign(std::size_t{side} * side, kNoGround);
    for (std::uint32_t boxes = in.byte() % 4; boxes > 0; --boxes) {
      const std::uint32_t left = in.byte(), top = in.byte(), right = in.byte(), bottom = in.byte();
      const auto height = static_cast<std::int16_t>(in.byte() * 8 - 1'000);
      for (std::uint32_t r = top; r < std::min(bottom, side); ++r) {
        for (std::uint32_t c = left; c < std::min(right, side); ++c) grid[std::size_t{r} * side + c] = height;
      }
    }
  }
  Stand stand{static_cast<double>(in.number()), static_cast<double>(in.number()), static_cast<double>(in.number())};
  if ((what & 1) != 0) stand.scale = in.point();
  std::vector<Point> seeds;
  for (int n = what >> 1 & 3; n > 0; --n) seeds.push_back(in.point());

  Model model;
  model.meshes.push_back({});
  Model::Mesh& mesh = model.meshes.front();
  const std::size_t corners = std::size_t{in.byte()} % 32 + 3;
  for (std::size_t i = 0; i < corners; ++i) mesh.corners.push_back(in.point());
  while (in.left() >= 3 && mesh.triangles.size() < 300) {
    for (int i = 0; i < 3; ++i) mesh.triangles.push_back(static_cast<std::uint32_t>(in.byte() % corners));
  }

  constexpr std::size_t kLayers = 20'000;
  CaveLayers layers(kLayers);
  // Some of them turned, and some both turned and as they are.
  if ((what & 8) != 0) (void)layers.add(model, stand, static_cast<double>(in.number()));
  if ((what & 24) != 8) (void)layers.add(model, stand);
  const CaveLayers::Found found = layers.find(seeds);
  const CaveFloor& floor = found.floor;
  if (found.layers > kLayers || found.reached > found.layers || found.standing > seeds.size()) std::abort();
  if ((found.reached == 0) != floor.cells.empty() || (found.standing == 0) != (found.reached == 0)) std::abort();
  if (floor.cells.size() > found.reached) std::abort();
  for (const CaveFloor::Cell& c : floor.cells) {
    if (!std::isfinite(c.height) || floor.at(c.column, c.row) != c.height) std::abort();
  }

  // The cave's cells on that grid too: every sample gets a height between the lowest and the highest that there was, and
  // what was no sea at its end keeps its own.
  if (side != 0) {
    for (const CaveFloor::Cell& c : floor.cells) {
      const auto column = static_cast<std::uint32_t>(c.column + 64), row = static_cast<std::uint32_t>(c.row + 64);
      if (column >= side || row >= side) continue;
      grid[std::size_t{row} * side + column] = static_cast<std::int16_t>(std::clamp(c.height, -3e3F, 3e3F) * 10);
    }
    const std::vector<std::int16_t> before = grid;
    std::int16_t low = 32'767, high = kNoGround;
    std::uint64_t none = 0, moved = 0;
    for (const std::int16_t h : before) {
      if (h != kNoGround) low = std::min(low, h);
      high = std::max(high, h);
      none += h == kNoGround ? 1 : 0;
    }
    const Evened evened = even_out(grid, side);
    if (evened.filled != (none == grid.size() ? 0 : none)) std::abort();
    for (std::size_t i = 0; i < grid.size(); ++i) {
      if (none != grid.size() && (grid[i] < low || grid[i] > high)) std::abort();
      moved += before[i] != kNoGround && grid[i] != before[i] ? 1 : 0;
    }
    if (moved > evened.sloped || evened.sloped > grid.size() - none) std::abort();
    if (even_out(grid, side + 1).filled != 0) std::abort();
  }

  // A whole sheet takes its time, so this half has one input in sixteen.
  if (what >> 4 != 0) return 0;
  SheetHeights sheet({60, 0, 0}, 100'000);
  (void)sheet.raise(model, stand);
  put_cave(sheet, floor, static_cast<double>(in.number()), 0, 0);
  const std::size_t ground = sheet.ground();
  if ((what & 1) != 0 && ground - sheet.drop_slabs().samples != sheet.ground()) std::abort();
  if (const std::size_t left = sheet.ground(); (what & 8) != 0) {
    const std::size_t marks = sheet.drop_marks(), gone = left - sheet.ground();
    if (gone < marks || gone > marks * 127) std::abort();
  }
  const std::uint32_t level = what >> 1 & 3;
  const auto tile = sheet.tile(level, 0, 0), beside = sheet.tile(level, 1, 0);
  if (tile.has_value() != (level < kHeightLevels) || beside.has_value() != tile.has_value()) std::abort();
  if (!tile) return 0;
  for (std::size_t y = 0; y < kHeightSamples; ++y) {
    if ((*tile)[y * kHeightSamples + kHeightSamples - 1] != (*beside)[y * kHeightSamples]) std::abort();
  }
  if (std::any_of(tile->begin(), tile->end(), [](std::int16_t v) { return v < kNoGround; })) std::abort();
  return 0;
}
