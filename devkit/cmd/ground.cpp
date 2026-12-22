#include "ground.hpp"

#include <algorithm>
#include <cmath>

namespace en::dk::cmd {
namespace {

constexpr float kBeside = 0.05f;

// How far the point lies outside the side from a to b, seen from above; negative within. The triangle turns so that its
// area counted this way is positive.
float outside(const Point& a, const Point& b, float x, float z) {
  const float dx = b.x - a.x, dz = b.z - a.z;
  const float length = std::hypot(dx, dz);
  return length == 0 ? std::hypot(x - a.x, z - a.z) : -(dx * (z - a.z) - dz * (x - a.x)) / length;
}

}  // namespace

Ground::Ground(float low_x, float low_z, float high_x, float high_z)
    : low_x_(low_x),
      low_z_(low_z),
      across_(static_cast<std::uint32_t>(std::clamp((high_x - low_x) / kCell, 0.0f, 1023.0f)) + 1),
      along_(static_cast<std::uint32_t>(std::clamp((high_z - low_z) / kCell, 0.0f, 1023.0f)) + 1),
      cells_(std::size_t{across_} * along_) {}

std::uint32_t Ground::cell_x(float x) const noexcept {
  return static_cast<std::uint32_t>(std::clamp((x - low_x_) / kCell, 0.0f, static_cast<float>(across_ - 1)));
}
std::uint32_t Ground::cell_z(float z) const noexcept {
  return static_cast<std::uint32_t>(std::clamp((z - low_z_) / kCell, 0.0f, static_cast<float>(along_ - 1)));
}

void Ground::add(const Model& model, const Point& at) {
  const float high_x = low_x_ + static_cast<float>(across_) * kCell;
  const float high_z = low_z_ + static_cast<float>(along_) * kCell;
  for (const Model::Mesh& mesh : model.meshes) {
    const auto corner = [&](std::size_t i) {
      const Point& p = mesh.corners[mesh.triangles[i]];
      return Point{p.x + at.x, p.y + at.y, p.z + at.z};
    };
    for (std::size_t i = 0; i + 2 < mesh.triangles.size(); i += 3) {
      Triangle t{corner(i), corner(i + 1), corner(i + 2)};
      const float area = (t.b.x - t.a.x) * (t.c.z - t.a.z) - (t.b.z - t.a.z) * (t.c.x - t.a.x);
      if (!(std::abs(area) > 1e-6f)) continue;  // seen from above it is a line
      if (area < 0) std::swap(t.b, t.c);
      const auto [x0, x1] = std::minmax({t.a.x, t.b.x, t.c.x});
      const auto [z0, z1] = std::minmax({t.a.z, t.b.z, t.c.z});
      if (x1 < low_x_ || z1 < low_z_ || x0 > high_x || z0 > high_z) continue;
      const std::uint32_t from_x = cell_x(x0 - kBeside), to_x = cell_x(x1 + kBeside);
      const std::uint32_t from_z = cell_z(z0 - kBeside), to_z = cell_z(z1 + kBeside);
      const std::size_t more = std::size_t{to_x - from_x + 1} * (to_z - from_z + 1);
      if (entries_ + more > kMostEntries) {
        full_ = true;
        return;
      }
      entries_ += more;
      const auto number = static_cast<std::uint32_t>(triangles_.size());
      triangles_.push_back(t);
      for (std::uint32_t z = from_z; z <= to_z; ++z) {
        for (std::uint32_t x = from_x; x <= to_x; ++x) cells_[std::size_t{z} * across_ + x].push_back(number);
      }
    }
  }
}

void Ground::heights(float x, float z, std::vector<float>& out) const {
  out.clear();
  if (x < low_x_ || z < low_z_) return;
  for (const std::uint32_t n : cells_[std::size_t{cell_z(z)} * across_ + cell_x(x)]) {
    const Triangle& t = triangles_[n];
    if (outside(t.a, t.b, x, z) > kBeside || outside(t.b, t.c, x, z) > kBeside || outside(t.c, t.a, x, z) > kBeside) {
      continue;
    }
    // The plane through the three corners, at the point.
    const float ux = t.b.x - t.a.x, uy = t.b.y - t.a.y, uz = t.b.z - t.a.z;
    const float vx = t.c.x - t.a.x, vy = t.c.y - t.a.y, vz = t.c.z - t.a.z;
    const float area = ux * vz - uz * vx;
    const float s = ((x - t.a.x) * vz - (z - t.a.z) * vx) / area, r = (ux * (z - t.a.z) - uz * (x - t.a.x)) / area;
    // Beside a steep and narrow triangle the plane runs far off: never past the triangle's own corners.
    const auto [low, high] = std::minmax({t.a.y, t.b.y, t.c.y});
    out.push_back(std::clamp(t.a.y + s * uy + r * vy, low, high));
  }
}

void Steps::add(float metres) {
  if (std::isfinite(metres)) all_.push_back(std::abs(metres));
}

Steps::Sum Steps::sum() {
  Sum out;
  out.samples = all_.size();
  if (all_.empty()) return out;
  std::sort(all_.begin(), all_.end());
  const auto mm = [](double metres) { return static_cast<std::uint64_t>(std::llround(std::min(metres, 1e9) * 1000)); };
  double squares = 0;
  for (const float v : all_) squares += static_cast<double>(v) * static_cast<double>(v);
  out.median_mm = mm(static_cast<double>(all_[all_.size() / 2]));
  out.most_of_all_mm = mm(static_cast<double>(all_[all_.size() * 95 / 100]));
  out.root_mean_square_mm = mm(std::sqrt(squares / static_cast<double>(all_.size())));
  out.largest_mm = mm(static_cast<double>(all_.back()));
  return out;
}

}  // namespace en::dk::cmd
