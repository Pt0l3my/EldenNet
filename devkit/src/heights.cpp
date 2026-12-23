#include "en/dk/heights.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "raster.hpp"

namespace en::dk {
namespace {

constexpr double kBeside = 0.05 / kHeightStep;  // 5 cm, in samples
constexpr double kWest = 27.5 * 256, kNorth = 64.5 * 256;

constexpr std::size_t kTileSamples = std::size_t{kHeightSamples - 1} * (kHeightSamples - 1);
constexpr std::size_t kLeastSlab = kTileSamples / 2, kLargeSlab = 8 * kTileSamples;
constexpr std::size_t kMark = 128;
constexpr int kLevel = 1, kMeets = 29;  // decimetres: what counts as level, and the step that WHY§94 has

// Whether a sample lies on an edge between two tiles, or beside one.
constexpr bool on_edge(std::size_t place) noexcept { return (place + 1) % (kHeightSamples - 1) <= 2; }

std::int16_t decimetres(double metres) noexcept {
  return static_cast<std::int16_t>(std::lround(std::clamp(metres * 10, -32766.0, 32767.0)));
}

}  // namespace

std::optional<SheetPlace> sheet_place(std::uint32_t sheet) noexcept {
  if (sheet == 0 || sheet == 1) return SheetPlace{60, kWest, kNorth};
  if (sheet == 10) return SheetPlace{61, kWest, kNorth};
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

SheetHeights::Slabs SheetHeights::drop_slabs() {
  Slabs out;
  std::vector<bool> seen(samples_.size());
  std::vector<std::uint32_t> piece, dropped;
  for (std::size_t start = 0; start < samples_.size(); ++start) {
    if (seen[start] || samples_[start] == kNoGround) continue;
    const int level = samples_[start];
    std::size_t border = 0, touched = 0, cut = 0;
    piece.assign(1, static_cast<std::uint32_t>(start));
    seen[start] = true;
    // One neighbour: whether the sheet has it, where it is, and whether the border to it would be a tile's edge.
    const auto look = [&](bool there, std::size_t at, bool edge) {
      const bool ground = there && samples_[at] != kNoGround;
      const int off = ground ? std::abs(samples_[at] - level) : 0;
      if (ground && off <= kLevel) {
        if (!seen[at]) piece.push_back(static_cast<std::uint32_t>(at));
        seen[at] = true;
        return;
      }
      ++border;
      touched += ground ? 1 : 0;
      cut += edge && (!ground || off > kMeets) ? 1 : 0;
    };
    for (std::size_t i = 0; i < piece.size(); ++i) {
      const std::size_t at = piece[i], column = at % kSide, row = at / kSide;
      look(column > 0, at - 1, on_edge(column));
      look(column + 1 < kSide, at + 1, on_edge(column));
      look(row > 0, at - kSide, on_edge(row));
      look(row + 1 < kSide, at + kSide, on_edge(row));
    }
    const bool cut_off = piece.size() >= kLeastSlab && piece.size() < kLargeSlab && 2 * cut > border;
    if (touched != 0 && !cut_off) continue;
    ++out.pieces;
    out.samples += piece.size();
    dropped.insert(dropped.end(), piece.begin(), piece.end());
  }
  // Only now, so that no piece is judged by what became of its neighbour.
  for (const std::uint32_t at : dropped) samples_[at] = kNoGround;
  return out;
}

std::uint32_t SheetHeights::drop_marks() {
  constexpr std::uint32_t kTile = kHeightSamples - 1, kNear = 4;
  enum : std::uint8_t { kNew, kHere, kLarge };  // not looked at, of the piece in hand, of one too large for a mark
  std::vector<std::uint8_t> state(samples_.size(), kNew);
  std::vector<std::uint32_t> piece;
  // Gathers the piece of ground round a sample, where corners count as touching. False when it is too large.
  const auto gather = [&](std::uint32_t start) {
    piece.assign(1, start);
    state[start] = kHere;
    for (std::size_t i = 0; i < piece.size(); ++i) {
      const std::uint32_t column = piece[i] % kSide, row = piece[i] / kSide;
      for (std::uint32_t r = row - (row > 0 ? 1 : 0); r <= std::min(row + 1, kSide - 1); ++r) {
        for (std::uint32_t c = column - (column > 0 ? 1 : 0); c <= std::min(column + 1, kSide - 1); ++c) {
          const std::uint32_t at = r * kSide + c;
          if (samples_[at] == kNoGround || state[at] == kHere) continue;
          if (state[at] == kLarge || piece.size() + 1 >= kMark) return false;
          state[at] = kHere;
          piece.push_back(at);
        }
      }
    }
    return true;
  };
  std::uint32_t out = 0;
  for (std::uint32_t tile = 0; tile < kHeightTiles * kHeightTiles; ++tile) {
    const std::uint32_t row = tile / kHeightTiles * kTile + kTile / 2, column = tile % kHeightTiles * kTile + kTile / 2;
    for (std::uint32_t r = row - kNear; r <= row + kNear; ++r) {
      for (std::uint32_t c = column - kNear; c <= column + kNear; ++c) {
        const std::uint32_t start = r * kSide + c;
        if (samples_[start] == kNoGround || state[start] != kNew) continue;
        const bool mark = gather(start);
        for (const std::uint32_t at : piece) {
          if (mark) samples_[at] = kNoGround;
          state[at] = kLarge;
        }
        out += mark ? 1 : 0;
      }
    }
  }
  return out;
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
