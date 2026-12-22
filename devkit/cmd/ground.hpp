#pragma once
// The few measures of the map's ground that the check compares with what was measured before (WHY§90, WHY§92): how high
// the ground lies under a point. No map is drawn from it.
#include <cstdint>
#include <limits>
#include <vector>

#include "en/dk/geometry.hpp"
#include "en/dk/model.hpp"

namespace en::dk::cmd {

// The triangles of one piece of land or more, in squares of 16 m over the ground.
class Ground {
 public:
  // The land lies within [low, high] across (x) and along (z), in metres; what lies outside is left out.
  Ground(float low_x, float low_z, float high_x, float high_z);

  void add(const Model& model, const Point& at);
  // Every surface over or under the point, in no order. A triangle also counts for a point up to 5 cm beside it, so
  // that two pieces that meet at an edge both answer there.
  void heights(float x, float z, std::vector<float>& out) const;

  [[nodiscard]] bool full() const noexcept { return full_; }  // more triangles than it takes: the answers lack some

 private:
  struct Triangle {
    Point a, b, c;
  };
  static constexpr float kCell = 16;
  static constexpr std::size_t kMostEntries = 24'000'000;

  [[nodiscard]] std::uint32_t cell_x(float x) const noexcept;
  [[nodiscard]] std::uint32_t cell_z(float z) const noexcept;

  float low_x_, low_z_;
  std::uint32_t across_, along_;
  std::vector<Triangle> triangles_;
  std::vector<std::vector<std::uint32_t>> cells_;
  std::size_t entries_ = 0;
  bool full_ = false;
};

// Differences of height, gathered and then summed up in whole millimetres.
class Steps {
 public:
  void add(float metres);
  struct Sum {
    std::uint64_t samples = 0;
    std::uint64_t median_mm = 0, most_of_all_mm = 0;  // half, and 95 in 100, are at most this
    std::uint64_t root_mean_square_mm = 0, largest_mm = 0;
  };
  [[nodiscard]] Sum sum();

 private:
  std::vector<float> all_;
};

struct Span {  // of heights, in metres
  float low = std::numeric_limits<float>::infinity(), high = -std::numeric_limits<float>::infinity();
  void add(float y) noexcept {
    low = y < low ? y : low;
    high = y > high ? y : high;
  }
  [[nodiscard]] bool any() const noexcept { return low <= high; }
};

}  // namespace en::dk::cmd
