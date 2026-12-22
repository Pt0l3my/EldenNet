#pragma once
// Numbers of the map's files, in the game's own metres and axes: y is up.
#include <cmath>

namespace en::dk {

struct Point {
  float x = 0, y = 0, z = 0;
  friend constexpr bool operator==(const Point&, const Point&) = default;
};
[[nodiscard]] inline bool finite(const Point& p) noexcept {
  return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
struct Box {
  Point low, high;
  friend constexpr bool operator==(const Box&, const Box&) = default;
};

}  // namespace en::dk
