#include "en/dk/heights.hpp"

#include <algorithm>
#include <cmath>

#include "raster.hpp"

namespace en::dk {
namespace {

constexpr double kBeside = 0.05 / kHeightStep;  // 5 cm, in samples

std::int16_t decimetres(double metres) noexcept {
  return static_cast<std::int16_t>(std::lround(std::clamp(metres * 10, -32766.0, 32767.0)));
}

}  // namespace

std::optional<SheetPlace> sheet_place(std::uint32_t sheet) noexcept {
  if (sheet == 0 || sheet == 1) return SheetPlace{60, 7'041, 16'688};
  if (sheet == 10) return SheetPlace{61, 7'120, 16'684};
  return std::nullopt;
}

void SheetHeights::raise(std::uint32_t column, std::uint32_t row, double metres) noexcept {
  if (column >= kSide || row >= kSide || !std::isfinite(metres)) return;
  std::int16_t& sample = samples_[std::size_t{row} * kSide + column];
  sample = std::max(sample, decimetres(metres));
}

bool SheetHeights::raise(const Model& model, const Stand& stand) {
  std::vector<raster::Corner> corners;
  for (const Model::Mesh& mesh : model.meshes) {
    corners.clear();
    corners.reserve(mesh.corners.size());
    for (const Point& p : mesh.corners) {
      const double x = static_cast<double>(p.x) * static_cast<double>(stand.scale.x) + stand.x;
      const double z = static_cast<double>(p.z) * static_cast<double>(stand.scale.z) + stand.z;
      corners.push_back({(x - place_.west) / kHeightStep, (place_.north - z) / kHeightStep,
                         static_cast<double>(p.y) * static_cast<double>(stand.scale.y) + stand.y});
    }
    for (std::size_t i = 0; i + 2 < mesh.triangles.size(); i += 3) {
      if (!raster::cover(
              corners[mesh.triangles[i]], corners[mesh.triangles[i + 1]], corners[mesh.triangles[i + 2]], kSide - 1,
              kBeside, work_left_, [](const raster::Climb&) { return true; },
              [&](std::uint32_t column, std::uint32_t row, double height) { raise(column, row, height); })) {
        return false;
      }
    }
  }
  return true;
}

void SheetHeights::fill_from(const SheetHeights& other) noexcept {
  for (std::size_t i = 0; i < samples_.size(); ++i) {
    if (samples_[i] == kNoGround) samples_[i] = other.samples_[i];
  }
}

std::size_t SheetHeights::ground() const noexcept {
  return samples_.size() - static_cast<std::size_t>(std::count(samples_.begin(), samples_.end(), kNoGround));
}

std::int16_t SheetHeights::sample(std::uint32_t level, std::uint32_t column, std::uint32_t row) const noexcept {
  if (level == 0) return at(column, row);
  if (level >= kHeightLevels || column > kSide || row > kSide) return kNoGround;
  const std::int32_t step = 1 << level;
  const auto x = static_cast<std::int32_t>(column << level), y = static_cast<std::int32_t>(row << level);
  std::int64_t sum = 0, weights = 0;
  for (std::int32_t dy = 1 - step; dy < step; ++dy) {
    for (std::int32_t dx = 1 - step; dx < step; ++dx) {
      if (x + dx < 0 || y + dy < 0) continue;
      const std::int16_t one = at(static_cast<std::uint32_t>(x + dx), static_cast<std::uint32_t>(y + dy));
      if (one == kNoGround) continue;
      const std::int64_t weight = (step - std::abs(dx)) * (step - std::abs(dy));
      sum += one * weight;
      weights += weight;
    }
  }
  if (weights == 0) return kNoGround;
  return static_cast<std::int16_t>(std::lround(static_cast<double>(sum) / static_cast<double>(weights)));
}

std::optional<HeightTile> SheetHeights::tile(std::uint32_t level, std::uint32_t column, std::uint32_t row) const {
  if (level >= kHeightLevels || column >= tiles(level) || row >= tiles(level)) return std::nullopt;
  constexpr std::uint32_t kSteps = kHeightSamples - 1;
  HeightTile out{};
  std::size_t next = 0;
  for (std::uint32_t y = 0; y <= kSteps; ++y) {
    for (std::uint32_t x = 0; x <= kSteps; ++x) out[next++] = sample(level, column * kSteps + x, row * kSteps + y);
  }
  return out;
}

}  // namespace en::dk
