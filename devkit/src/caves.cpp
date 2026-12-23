#include "en/dk/caves.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <utility>

#include "pieces.hpp"
#include "raster.hpp"

namespace en::dk {
namespace {

constexpr double kGentle = 0.6427876;  // the cosine of 50 degrees
constexpr float kStep = 2.9f;          // metres that a step from one cell to the next may climb (WHY§94)
constexpr float kStands = 2;           // metres between a seed and the surface it stands on
constexpr float kSame = 0.05f;         // two surfaces of one cell as near as this are one
constexpr double kBeside = 0.05 / kCaveCell;
// Metres of a piece that is no backdrop. Ten of the twelve maps measured have none wider than 657 m; the other two have
// one of 1,169 m, which passed for a castle's floor and is the land round it, and one of 1,380 (y1.45).
constexpr float kWidest = 1'024;

// A layer's cell: the way its corners go, its row and its column, each counted from 8 km before the map's origin.
constexpr std::uint32_t kBits = 13, kMask = (1u << kBits) - 1, kRow = 1u << kBits;
constexpr std::int32_t kHalf = 1 << (kBits - 1);
constexpr std::uint32_t kAgainst = 1u << (2 * kBits);
constexpr std::uint32_t cell_of(std::uint32_t column, std::uint32_t row) noexcept { return row << kBits | column; }

std::optional<std::uint32_t> cell_at(float x, float z) noexcept {
  const double column = std::floor(static_cast<double>(x) / kCaveCell) + kHalf;
  const double row = std::floor(static_cast<double>(z) / kCaveCell) + kHalf;
  if (!(column >= 0 && column <= kMask && row >= 0 && row <= kMask)) return std::nullopt;
  return cell_of(static_cast<std::uint32_t>(column), static_cast<std::uint32_t>(row));
}

class Joined {
 public:
  explicit Joined(std::size_t count) : up_(count) { std::iota(up_.begin(), up_.end(), 0u); }
  std::uint32_t top(std::uint32_t i) noexcept {
    while (up_[i] != i) i = up_[i] = up_[up_[i]];
    return i;
  }
  void join(std::uint32_t a, std::uint32_t b) noexcept {
    a = top(a);
    b = top(b);
    if (a != b) up_[std::max(a, b)] = std::min(a, b);
  }

 private:
  std::vector<std::uint32_t> up_;
};

}  // namespace

float CaveFloor::at(std::int64_t column, std::int64_t row) const noexcept {
  if (column < -kHalf || column >= kHalf || row < -kHalf || row >= kHalf) return kNone;
  const auto key = [](std::int64_t r, std::int64_t c) { return r * (std::int64_t{1} << 32) + c; };
  const std::int64_t wanted = key(row, column);
  const auto cell = std::lower_bound(cells.begin(), cells.end(), wanted, [&](const Cell& c, std::int64_t w) {
    return key(c.row, c.column) < w;
  });
  return cell != cells.end() && cell->row == row && cell->column == column ? cell->height : kNone;
}

bool CaveLayers::add(const Model& model, const Stand& stand, double turn) {
  if (turn == 0) return gather(model, stand, 0, 1, layers_[kUnturned]);
  const double angle = turn * std::numbers::pi / 180, sine = std::sin(angle), cosine = std::cos(angle);
  return gather(model, stand, sine, cosine, layers_[kWithClock]) &&
         gather(model, stand, -sine, cosine, layers_[kAgainstClock]);
}

bool CaveLayers::gather(const Model& model, const Stand& stand, double sine, double cosine,
                        std::vector<Layer>& layers) {
  std::size_t others = 0;  // what the other two hold: the room is for all three
  for (const std::vector<Layer>& l : layers_) others += &l == &layers ? 0 : l.size();
  std::vector<raster::Corner> corners;
  bool room = true;
  for (const Model::Mesh& mesh : model.meshes) {
    corners.clear();
    corners.reserve(mesh.corners.size());
    for (const Point& p : mesh.corners) {
      const double east = static_cast<double>(p.x) * static_cast<double>(stand.scale.x);
      const double north = static_cast<double>(p.z) * static_cast<double>(stand.scale.z);
      const double x = east * cosine + north * sine + stand.x, z = north * cosine - east * sine + stand.z;
      // In cells from the middle of the first one.
      corners.push_back({x / kCaveCell + kHalf - 0.5, z / kCaveCell + kHalf - 0.5,
                         static_cast<double>(p.y) * static_cast<double>(stand.scale.y) + stand.y});
    }
    for (std::size_t i = 0; i + 2 < mesh.triangles.size(); i += 3) {
      std::uint32_t way = 0;
      const bool done = raster::cover(
          corners[mesh.triangles[i]], corners[mesh.triangles[i + 1]], corners[mesh.triangles[i + 2]], kMask, kBeside,
          work_left_,
          [&](const raster::Climb& climb) {
            way = climb.against_the_clock ? kAgainst : 0;
            return 1 / std::hypot(1.0, std::hypot(climb.x, climb.y) / kCaveCell) >= kGentle;
          },
          [&](std::uint32_t column, std::uint32_t row, double height) {
            if (!(std::abs(height) < 1e6)) return;
            room = room && others + layers.size() < most_;
            if (room) layers.push_back({way | cell_of(column, row), static_cast<float>(height)});
          });
      if (!done || !room) return false;
    }
  }
  return true;
}

CaveLayers::Found CaveLayers::find(std::span<const Point> seeds) {
  Found out;
  // By the way the corners go, then by cell, then from the lowest up.
  const auto put_in_order = [](std::vector<Layer>& layers) {
    std::sort(layers.begin(), layers.end(), [](const Layer& a, const Layer& b) {
      return a.cell != b.cell ? a.cell < b.cell : a.height < b.height;
    });
    layers.erase(std::unique(layers.begin(), layers.end(),
                             [](const Layer& a, const Layer& b) {
                               return a.cell == b.cell && b.height - a.height <= kSame;
                             }),
                 layers.end());
  };
  const auto first_of = [](const std::vector<Layer>& layers, std::uint32_t cell) {
    return static_cast<std::size_t>(std::lower_bound(layers.begin(), layers.end(), cell,
                                                     [](const Layer& l, std::uint32_t c) { return l.cell < c; }) -
                                    layers.begin());
  };
  // The surfaces of one way that seeds stand on: the nearest to each.
  const auto stood_on = [&](const std::vector<Layer>& layers, std::uint32_t way) {
    std::vector<std::uint32_t> found;
    for (const Point& seed : seeds) {
      if (!finite(seed)) continue;
      const auto cell = cell_at(seed.x, seed.z);
      if (!cell) continue;
      std::optional<std::size_t> nearest;
      for (std::size_t i = first_of(layers, way | *cell); i < layers.size() && layers[i].cell == (way | *cell); ++i) {
        const float off = std::abs(layers[i].height - seed.y);
        if (off <= kStands && (!nearest || off < std::abs(layers[*nearest].height - seed.y))) nearest = i;
      }
      if (nearest) found.push_back(static_cast<std::uint32_t>(*nearest));
    }
    return found;
  };
  for (std::vector<Layer>& layers : layers_) put_in_order(layers);
  std::vector<Layer> all = std::move(layers_[kUnturned]);
  // Every map with enough people in it has its floors against the clock (y1.43, y1.45), so that is what holds where
  // nobody tells.
  out.against_the_clock = stood_on(all, kAgainst).size() >= stood_on(all, 0).size();
  const std::uint32_t floors = out.against_the_clock ? kAgainst : 0;
  out.turned_with = static_cast<std::uint32_t>(stood_on(layers_[kWithClock], floors).size());
  out.turned_against = static_cast<std::uint32_t>(stood_on(layers_[kAgainstClock], floors).size());
  if (out.turns_known()) {
    const std::vector<Layer>& turned = layers_[out.turned_with > out.turned_against ? kWithClock : kAgainstClock];
    all.insert(all.end(), turned.begin(), turned.end());
    put_in_order(all);
  }
  for (std::vector<Layer>& layers : layers_) layers = {};
  const std::vector<std::uint32_t> stood = stood_on(all, floors);
  out.standing = static_cast<std::uint32_t>(stood.size());
  out.other_way = static_cast<std::uint32_t>(stood_on(all, floors ^ kAgainst).size());

  const std::size_t border = first_of(all, kAgainst);
  const std::size_t from = out.against_the_clock ? border : 0, to = out.against_the_clock ? all.size() : border;
  out.layers = to - from;
  if (stood.empty()) return out;

  // Each layer with those of the next cell eastward and northward. All of it is sorted, so the other cell's first layer
  // only ever moves on.
  Joined joined(all.size());
  std::size_t east = from, north = from;
  for (std::size_t i = from; i < to; ++i) {
    const std::uint32_t cell = all[i].cell;
    const auto look = [&](std::size_t& other, std::uint32_t wanted) {
      while (other < to && all[other].cell < wanted) ++other;
      for (std::size_t j = other; j < to && all[j].cell == wanted; ++j) {
        if (std::abs(all[j].height - all[i].height) <= kStep) {
          joined.join(static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(j));
        }
      }
    };
    if ((cell & kMask) != kMask) look(east, cell + 1);
    if ((cell >> kBits & kMask) != kMask) look(north, cell + kRow);
  }
  std::vector<std::uint32_t> tops;
  for (const std::uint32_t i : stood) tops.push_back(joined.top(i));
  std::sort(tops.begin(), tops.end());
  tops.erase(std::unique(tops.begin(), tops.end()), tops.end());

  // By row, by column, and from the lowest up, as they are sorted: the last of a cell is its topmost.
  std::uint32_t last = ~0u;
  for (std::size_t i = from; i < to; ++i) {
    if (!std::binary_search(tops.begin(), tops.end(), joined.top(static_cast<std::uint32_t>(i)))) continue;
    ++out.reached;
    if (all[i].cell == last) {
      out.floor.cells.back().height = all[i].height;
      continue;
    }
    last = all[i].cell;
    const auto number = [](std::uint32_t n) {
      return static_cast<std::int16_t>(static_cast<std::int32_t>(n & kMask) - kHalf);
    };
    out.floor.cells.push_back({number(last >> kBits), number(last), all[i].height});
  }
  for (const std::uint32_t i : stood) {
    const auto number = [](std::uint32_t n) { return static_cast<std::int64_t>(n & kMask) - kHalf; };
    out.on_top += out.floor.at(number(all[i].cell), number(all[i].cell >> kBits)) == all[i].height ? 1 : 0;
  }
  return out;
}

proto::Expected<Cave, Fault> read_cave(const GameFiles& files, MapId map, std::span<const Point> seeds,
                                       const StopToken& stop) {
  Cave out;
  const auto placement = pieces::placement(files, map, out.pieces);
  if (!placement) return proto::Unexpected{out.pieces.fault.value_or(Fault{FaultKind::NotFound})};
  // Whoever stands somewhere: characters, the places players begin at, and stand-ins (WHY§93).
  std::vector<Point> all(seeds.begin(), seeds.end());
  for (const Placement::Part& p : placement->parts) {
    if ((p.type == 2 || p.type == 4 || p.type == 10) && finite(p.position)) all.push_back(p.position);
  }
  out.seeds = static_cast<std::uint32_t>(all.size());

  CaveLayers layers;
  const bool whole = pieces::each(
      files, map, *placement, stop, out.pieces,
      [&](std::string_view name) {
        // A group of its own holds the pieces seen from afar (WHY§91, WHY§92).
        const bool afar = name.size() > 2 && name[1] == '9' && (name[2] == '0' || name[2] == '1');
        out.coarse += afar ? 1 : 0;
        return !afar;
      },
      [&](const Placement::Model&, const Model& model, std::span<const Placement::Part* const> parts) {
        const float wide = pieces::width(model);
        if (!(wide <= kWidest)) {
          out.narrowest_backdrop = out.backdrops == 0 ? wide : std::min(out.narrowest_backdrop, wide);
          ++out.backdrops;
          return true;
        }
        out.widest = std::max(out.widest, wide);
        for (const Placement::Part* const part : parts) {
          ++out.pieces.placed;
          const auto stand = pieces::stand(*part);
          const pieces::Turn turn = pieces::turn(*part);
          if (!stand || turn == pieces::Turn::Tilted) {
            ++out.pieces.left_out;
            out.tilted += stand ? 1 : 0;
            continue;
          }
          const bool upright = turn == pieces::Turn::Upright;
          out.turned += upright ? 1 : 0;
          out.cut_short = !layers.add(model, *stand, upright ? static_cast<double>(part->turn.y) : 0) || out.cut_short;
        }
        return true;
      });
  if (!whole || stop.stop()) return proto::Unexpected{Fault{FaultKind::Stopped}};
  out.found = layers.find(all);
  if (!out.found.turns_known()) out.pieces.left_out += out.turned;
  return out;
}

void put_cave(SheetHeights& sheet, const CaveFloor& floor, double x, double y, double z) {
  const SheetPlace& place = sheet.place();
  // A cell's middle lies less than its side away, east or west and north or south, from the samples that take it.
  constexpr double kReach = kCaveCell / kHeightStep - 1e-9;
  for (const CaveFloor::Cell& cell : floor.cells) {
    const double column = (x + (cell.column + 0.5) * kCaveCell - place.west) / kHeightStep;
    const double row = (place.north - z - (cell.row + 0.5) * kCaveCell) / kHeightStep;
    const raster::Run columns = raster::run(column - kReach, column + kReach, SheetHeights::kSide - 1);
    const raster::Run rows = raster::run(row - kReach, row + kReach, SheetHeights::kSide - 1);
    for (std::uint32_t r = rows.first; r <= rows.last; ++r) {
      for (std::uint32_t c = columns.first; c <= columns.last; ++c) {
        sheet.raise(c, r, static_cast<double>(cell.height) + y);
      }
    }
  }
}

std::optional<std::vector<MapGround>> put_maps(const GameFiles& files, Land& land, std::span<const MapPut> puts,
                                               const StopToken& stop) {
  std::vector<MapGround> out;
  SheetHeights maps(land.heights.place());
  for (const MapPut& put : puts) {
    MapGround& ground = out.emplace_back();
    auto cave = read_cave(files, put.map, {}, stop);
    if (!cave) {
      if (cave.error().kind == FaultKind::Stopped) return std::nullopt;
      ground.fault = cave.error();
      continue;
    }
    put_cave(maps, cave->found.floor, put.x, put.y, put.z);
    ground.cells = cave->found.floor.cells.size();
    cave->found.floor = {};
    ground.cave = std::move(*cave);
  }
  std::size_t at = 0;
  for (std::uint32_t row = 0; row < SheetHeights::kSide; ++row) {
    for (std::uint32_t column = 0; column < SheetHeights::kSide; ++column, ++at) {
      const std::int16_t height = maps.at(column, row);
      if (height <= land.heights.at(column, row)) continue;  // no ground is the lowest of all
      land.heights.raise(column, row, height / 10.0);
      land.of[at] = GroundOf::Maps;
    }
  }
  return out;
}

}  // namespace en::dk
