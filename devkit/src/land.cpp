#include "en/dk/land.hpp"

#include <cmath>
#include <utility>

#include "pieces.hpp"

namespace en::dk {
namespace {

constexpr double kSquare = 1'024;  // metres of a large square's side
// The small tiles are centred on their numbers, so a square of four by four begins half a tile before its own number.
constexpr double kBefore = 128;
constexpr double kReach = 256;     // how far a piece may reach past its square: up to 133 m was seen (WHY§92)
constexpr std::uint8_t kLarge = 2, kFar = 99, kFarKind = 90;

double middle(std::uint8_t square) noexcept { return square * kSquare - kBefore + kSquare / 2; }

struct Squares {
  std::uint8_t first = 0, last = 0;
};
Squares squares(double from, double to) noexcept {
  const auto number = [](double at) {
    return static_cast<std::uint8_t>(std::clamp(std::floor((at + kBefore) / kSquare), 0.0, 99.0));
  };
  return {number(from - kReach), number(to + kReach)};
}

// Calls `count` with the tile of every sample that has ground, once for each tile that it belongs to.
template <class Count>
void each_sample(Land& land, const Count& count) {
  constexpr std::uint32_t kSteps = kHeightSamples - 1;
  std::size_t tile = 0;
  for (std::uint32_t row = 0; row < kHeightTiles; ++row) {
    for (std::uint32_t column = 0; column < kHeightTiles; ++column, ++tile) {
      for (std::uint32_t y = 0; y <= kSteps; ++y) {
        for (std::uint32_t x = 0; x <= kSteps; ++x) {
          if (land.heights.at(column * kSteps + x, row * kSteps + y) != kNoGround) count(land.tiles[tile]);
        }
      }
    }
  }
}

}  // namespace

proto::Expected<Land, Fault> read_land(const GameFiles& files, std::uint32_t sheet, const StopToken& stop) {
  const auto place = sheet_place(sheet);
  if (!place || sheet == 1) return proto::Unexpected{Fault{FaultKind::Unsupported, 0, sheet, 0}};
  constexpr double kFrame = (SheetHeights::kSide - 1) * kHeightStep;
  const Squares columns = squares(place->west, place->west + kFrame);
  const Squares rows = squares(place->north - kFrame, place->north);
  const auto stopped = [] { return proto::Unexpected{Fault{FaultKind::Stopped}}; };

  Land out{SheetHeights(*place), {}, {}, 0, 0, std::vector<TileGround>(kHeightTiles * kHeightTiles), false};
  for (std::uint8_t column = columns.first; column <= columns.last; ++column) {
    for (std::uint8_t row = rows.first; row <= rows.last; ++row) {
      if (stop.stop()) return stopped();
      const MapId map{place->area, column, row, kLarge};
      const auto placement = pieces::placement(files, map, out.squares);
      if (!placement) continue;
      const bool whole = pieces::each(
          files, map, *placement, stop, out.squares, [](std::string_view) { return true; },
          [&](const Placement::Model&, const Model& model, std::span<const Placement::Part* const> parts) {
            for (const Placement::Part* const part : parts) {
              ++out.squares.placed;
              auto stand = pieces::stand(*part);
              if (!stand) {
                ++out.squares.left_out;
                continue;
              }
              stand->x += middle(column);
              stand->z += middle(row);
              out.cut_short = !out.heights.raise(model, *stand) || out.cut_short;
            }
            return true;
          });
      if (!whole) return stopped();
    }
  }
  if (out.squares.maps == 0) return proto::Unexpected{out.squares.fault.value_or(Fault{FaultKind::NotFound})};
  out.from_squares = out.heights.ground();
  each_sample(out, [](TileGround& t) { ++t.squares; });

  // One piece for each large square, centred on it: 90, then the square's column and row (WHY§92). The pieces of the
  // other kinds are not of the land alone.
  const MapId view{place->area, 0, 0, kFar};
  if (const auto placement = pieces::placement(files, view, out.afar)) {
    SheetHeights behind(*place);
    const bool whole = pieces::each(
        files, view, *placement, stop, out.afar,
        [&](std::string_view name) {
          const auto n = piece_number(name);
          return n && n->column == kFarKind && n->row >= columns.first && n->row <= columns.last &&
                 n->piece >= rows.first && n->piece <= rows.last;
        },
        [&](const Placement::Model& m, const Model& model, std::span<const Placement::Part* const> parts) {
          const auto n = *piece_number(m.name);
          out.afar.placed += static_cast<std::uint32_t>(parts.size());
          out.cut_short = !behind.raise(model, {middle(n.row), 0, middle(n.piece)}) || out.cut_short;
          return true;
        });
    if (!whole) return stopped();
    out.heights.fill_from(behind);
  }
  each_sample(out, [](TileGround& t) { ++t.afar; });  // those with ground from either
  out.from_afar = out.heights.ground() - out.from_squares;
  constexpr std::uint32_t kAll = kHeightSamples * kHeightSamples;
  for (TileGround& t : out.tiles) t.afar = static_cast<std::uint16_t>(t.afar - t.squares);
  for (TileGround& t : out.tiles) t.none = static_cast<std::uint16_t>(kAll - t.squares - t.afar);
  return out;
}

}  // namespace en::dk
