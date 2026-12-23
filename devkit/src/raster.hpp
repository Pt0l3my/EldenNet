#pragma once
// The points of a grid that a triangle lies over, seen from above, each with the triangle's height there.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace en::dk::raster {

struct Corner {
  double x = 0, y = 0;   // in steps of the grid, from its first point
  double height = 0;     // metres
};

struct Climb {
  double x = 0, y = 0;            // metres a step
  bool against_the_clock = false;  // the way the corners go round, with x to the right and y up
};

struct Run {
  std::uint32_t first = 1, last = 0;
};
// The whole numbers from `low` to `high` that are at most `most`; none for what is no number.
inline Run run(double low, double high, std::uint32_t most) noexcept {
  low = std::max(std::ceil(low), 0.0);
  high = std::min(std::floor(high), static_cast<double>(most));
  if (!(low <= high)) return {};
  return {static_cast<std::uint32_t>(low), static_cast<std::uint32_t>(high)};
}

// Calls at(column, row, height) for every point up to `beside` steps from the triangle, none past `most`. `accept` is
// asked first, by how the triangle climbs. Each row and each point costs one of `work`; false when it is used up.
template <class Accept, class At>
bool cover(const Corner& a, Corner b, Corner c, std::uint32_t most, double beside, std::uint64_t& work,
           const Accept& accept, const At& at) {
  double area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
  if (!(std::abs(area) > 1e-7)) return true;  // seen from above it is a line, or no triangle at all
  const double up_b = b.height - a.height, up_c = c.height - a.height;
  const Climb climb{(up_b * (c.y - a.y) - up_c * (b.y - a.y)) / area,
                    (up_c * (b.x - a.x) - up_b * (c.x - a.x)) / area, area > 0};
  if (!accept(climb)) return true;
  if (area < 0) std::swap(b, c);

  // How far a point lies outside a side: x * its column + y * its row + at.
  struct Side {
    double x = 0, y = 0, at = 0;
    Side(const Corner& from, const Corner& to) noexcept {
      const double dx = to.x - from.x, dy = to.y - from.y, length = std::hypot(dx, dy);
      x = dy / length;
      y = -dx / length;
      at = -(x * from.x + y * from.y);
    }
  };
  const Side sides[] = {{a, b}, {b, c}, {c, a}};
  const auto [low_x, high_x] = std::minmax({a.x, b.x, c.x});
  const auto [low_y, high_y] = std::minmax({a.y, b.y, c.y});
  // Beside a steep and narrow triangle its plane runs far off, so a height is held between the corners' own.
  const auto [low, high] = std::minmax({a.height, b.height, c.height});
  const Run rows = run(low_y - beside, high_y + beside, most);
  for (std::uint32_t row = rows.first; row <= rows.last; ++row) {
    double from = low_x - beside, to = high_x + beside;
    bool none = false;
    for (const Side& s : sides) {
      const double rest = beside - s.at - s.y * row;  // x * column may be this at most
      if (s.x > 0) {
        to = std::min(to, rest / s.x);
      } else if (s.x < 0) {
        from = std::max(from, rest / s.x);
      } else {
        none = none || !(rest >= 0);
      }
    }
    const Run columns = none ? Run{} : run(from, to, most);
    const std::uint64_t cost = 1 + (columns.first <= columns.last ? columns.last - columns.first + 1 : 0);
    if (cost > work) {
      work = 0;
      return false;
    }
    work -= cost;
    for (std::uint32_t column = columns.first; column <= columns.last; ++column) {
      at(column, row, std::clamp(a.height + (column - a.x) * climb.x + (row - a.y) * climb.y, low, high));
    }
  }
  return true;
}

}  // namespace en::dk::raster
