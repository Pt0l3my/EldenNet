#pragma once
// How high the ground lies under a sheet of the map, for the map's relief (0013 §14): a grid of samples 4 m apart, seen
// from above, each the topmost surface there. Tiles of it are cut as GraceUI's map takes them (WHY§734).
//
// A world position is in metres: x runs east and z north, and one map unit is a metre (WHY§78).
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/geometry.hpp"
#include "en/dk/model.hpp"

namespace en::dk {

inline constexpr std::uint32_t kHeightTiles = 41;    // of a sheet, across and down, at level 0
inline constexpr std::uint32_t kHeightSamples = 65;  // of a tile's side: the last ones are the next tile's first
inline constexpr std::uint32_t kHeightLevels = 3;
inline constexpr double kHeightStep = 4;             // metres between two samples at level 0
inline constexpr std::int16_t kNoGround = -32767;    // GraceUI's word for a sample where nothing was read

// Whole decimetres, row by row from the north, each from west to east.
using HeightTile = std::array<std::int16_t, std::size_t{kHeightSamples} * kHeightSamples>;

// Where the frame of a sheet lies in its open world: its west edge and its north edge, in metres. All three sheets
// share one, and it lies on the edges of the world's own tiles of 256 m, which are centred on their numbers: the sheet's
// tile in the north-west is the world's 28 by 64 (y1.43). The underground's ground is first carried onto the base map's
// world.
struct SheetPlace {
  std::uint8_t area = 0;
  double west = 0, north = 0;
};
[[nodiscard]] std::optional<SheetPlace> sheet_place(std::uint32_t sheet) noexcept;

// Where a model stands in the world: scaled, then moved. Whether it is turned as well is no business of this.
struct Stand {
  double x = 0, y = 0, z = 0;
  Point scale{1, 1, 1};
};

// For the map's relief every sample gets a height. A gap is filled evenly from the ground round it, over the whole grid,
// so that no tile's edge shows. Where the game's sea stops along a tile's edge for at least half of it, at nothing or at
// another height, that would be a wall as straight as a ruler: from there to a kilometre inwards the sea gives way, ever
// less, and slopes to what lies beyond. All other ground stays exactly as it is, and a grid without any stays without.
// A grid is `side` samples each way, at most a sheet's, and a tile's edge runs through every 64th; one of any other
// size than its side says is left alone.
struct Evened {
  std::uint64_t filled = 0;  // samples that had no ground
  std::uint64_t sloped = 0;  // samples of the sea within a kilometre of such an end
};
Evened even_out(std::span<std::int16_t> samples, std::uint32_t side);

class SheetHeights {
 public:
  static constexpr std::uint32_t kSide = kHeightTiles * (kHeightSamples - 1) + 1;  // samples across, and down

  // The base map's ground is some 30 million triangles of a few square metres each, and a triangle costs one for each row
  // of samples it reaches and one for each sample.
  static constexpr std::uint64_t kMostWork = 1ull << 30;

  explicit SheetHeights(const SheetPlace& place, std::uint64_t most_work = kMostWork)
      : place_(place), samples_(std::size_t{kSide} * kSide, kNoGround), work_left_(most_work) {}

  // Raises the samples that the model lies over. A sample up to 5 cm beside a triangle counts as under it, so that no
  // crack shows where two pieces meet. False once that has taken more work than any sheet of the game asks for: what
  // follows is then left out.
  bool raise(const Model& model, const Stand& stand);
  // One sample, for a caller with ground of its own. A height that is no finite number is passed over.
  void raise(std::uint32_t column, std::uint32_t row, double metres) noexcept;
  // Takes the other's sample wherever this one has none.
  void fill_from(const SheetHeights& other) noexcept;

  // The game lays its sea out square by square, also where nobody ever sees it: far below a mountain, or behind a tree
  // that is painted on the map. In a relief such a square is a pit or a slab with straight sides. This takes away each
  // level piece that no ground touches. Of those between half a tile and eight it also takes each that is cut off along
  // the tiles' own edges for more than half of its border, with no ground beyond that is within a step of it. A lake has
  // the shores it has, and stays.
  struct Slabs {
    std::uint32_t pieces = 0;
    std::uint64_t samples = 0;
  };
  Slabs drop_slabs();
  // A tile without land of its own can still have a model of some metres at its very middle, up to 60 m across: a mark
  // in the sea, or in nothing (y1.46). This takes away each piece of ground under 128 samples (some 2,000 square metres)
  // that touches no other and has a sample within 16 m of a tile's middle, and says how many those were.
  std::uint32_t drop_marks();

  // en::dk::even_out over the whole sheet, once all the ground is there.
  Evened even_out() { return dk::even_out(samples_, kSide); }

  [[nodiscard]] const SheetPlace& place() const noexcept { return place_; }
  [[nodiscard]] std::int16_t at(std::uint32_t column, std::uint32_t row) const noexcept {
    return column < kSide && row < kSide ? samples_[std::size_t{row} * kSide + column] : kNoGround;
  }
  [[nodiscard]] std::size_t ground() const noexcept;  // samples that have some

  // How many tiles a level has across, and down: 41, 21 and 11, each level's covering twice as much as the last's.
  [[nodiscard]] static constexpr std::uint32_t tiles(std::uint32_t level) noexcept {
    return level < kHeightLevels ? (kHeightTiles + (1u << level) - 1) >> level : 0;
  }
  // How many samples a level has across, and down: 2,625, 1,313 and 657.
  [[nodiscard]] static constexpr std::uint32_t side(std::uint32_t level) noexcept {
    return level < kHeightLevels ? ((kSide - 1) >> level) + 1 : 0;
  }
  // A level's sample, the column counted from the west and the row from the north. A coarser one is the mean of the
  // ground round it, the nearer the heavier.
  [[nodiscard]] std::int16_t sample(std::uint32_t level, std::uint32_t column, std::uint32_t row) const noexcept;
  // Two tiles agree along their edge at every level. None past the level's last tile.
  [[nodiscard]] std::optional<HeightTile> tile(std::uint32_t level, std::uint32_t column, std::uint32_t row) const;

 private:
  SheetPlace place_;
  std::vector<std::int16_t> samples_;
  std::uint64_t work_left_;
};

}  // namespace en::dk
