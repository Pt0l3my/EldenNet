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
constexpr float kLeastPiece = 32;  // metres of a square's narrowest piece that is land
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

}  // namespace

std::optional<Land> bare_land(std::uint32_t sheet) {
  const auto place = sheet_place(sheet);
  if (!place) return std::nullopt;
  constexpr std::size_t kAll = std::size_t{SheetHeights::kSide} * SheetHeights::kSide;
  return Land{SheetHeights(*place), {}, {}, std::vector<GroundOf>(kAll, GroundOf::None), {}, 0, 0, false};
}

GroundTally count_ground(const Land& land) {
  constexpr std::uint32_t kSteps = kHeightSamples - 1;
  GroundTally out;
  for (const GroundOf of : land.of) {
    out.squares += of == GroundOf::Squares ? 1 : 0;
    out.afar += of == GroundOf::Afar ? 1 : 0;
    out.maps += of == GroundOf::Maps ? 1 : 0;
  }
  out.tiles.reserve(std::size_t{kHeightTiles} * kHeightTiles);
  for (std::uint32_t row = 0; row < kHeightTiles; ++row) {
    for (std::uint32_t column = 0; column < kHeightTiles; ++column) {
      TileGround& t = out.tiles.emplace_back();
      for (std::uint32_t y = 0; y <= kSteps; ++y) {
        const std::size_t first = std::size_t{row * kSteps + y} * SheetHeights::kSide + std::size_t{column} * kSteps;
        for (std::size_t at = first; at <= first + kSteps; ++at) {
          switch (land.of[at]) {
            case GroundOf::None: ++t.none; break;
            case GroundOf::Squares: ++t.squares; break;
            case GroundOf::Afar: ++t.afar; break;
            case GroundOf::Maps: ++t.maps; break;
          }
        }
      }
    }
  }
  return out;
}

proto::Expected<Land, Fault> read_land(const GameFiles& files, std::uint32_t sheet, const StopToken& stop) {
  auto bare = bare_land(sheet);
  if (!bare || sheet == 1) return proto::Unexpected{Fault{FaultKind::Unsupported, 0, sheet, 0}};
  Land out = std::move(*bare);
  const SheetPlace place = out.heights.place();
  constexpr double kFrame = (SheetHeights::kSide - 1) * kHeightStep;
  const Squares columns = squares(place.west, place.west + kFrame);
  const Squares rows = squares(place.north - kFrame, place.north);
  const auto stopped = [] { return proto::Unexpected{Fault{FaultKind::Stopped}}; };

  const auto mark = [&out](GroundOf of) {  // the samples with ground that nobody's was yet
    std::size_t at = 0;
    for (std::uint32_t row = 0; row < SheetHeights::kSide; ++row) {
      for (std::uint32_t column = 0; column < SheetHeights::kSide; ++column, ++at) {
        if (out.heights.at(column, row) == kNoGround) {
          out.of[at] = GroundOf::None;
        } else if (out.of[at] == GroundOf::None) {
          out.of[at] = of;
        }
      }
    }
  };
  for (std::uint8_t column = columns.first; column <= columns.last; ++column) {
    for (std::uint8_t row = rows.first; row <= rows.last; ++row) {
      if (stop.stop()) return stopped();
      const MapId map{place.area, column, row, kLarge};
      const auto placement = pieces::placement(files, map, out.squares);
      if (!placement) continue;
      const bool whole = pieces::each(
          files, map, *placement, stop, out.squares, [](std::string_view) { return true; },
          [&](const Placement::Model&, const Model& model, std::span<const Placement::Part* const> parts) {
            if (pieces::width(model) < kLeastPiece) {
              ++out.specks;
              return true;
            }
            for (const Placement::Part* const part : parts) {
              ++out.squares.placed;
              auto stand = pieces::stand(*part);
              if (!stand || pieces::turn(*part) != pieces::Turn::None) {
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
  out.marks = out.heights.drop_marks();  // before the far view, whose sea they would stand in
  mark(GroundOf::Squares);

  // One piece for each large square, centred on it: 90, then the square's column and row (WHY§92). The pieces of the
  // other kinds are not of the land alone.
  const MapId view{place.area, 0, 0, kFar};
  if (const auto placement = pieces::placement(files, view, out.afar)) {
    SheetHeights behind(place);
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
  out.slabs = out.heights.drop_slabs();
  mark(GroundOf::Afar);
  return out;
}

}  // namespace en::dk
