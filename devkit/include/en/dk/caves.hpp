#pragma once
// The floor of a map under the ground, where rock lies over halls and halls over halls, so that what is topmost is
// mostly not where anyone walks. The rule (WHY§94): of every floor no steeper than 50 degrees, in cells of 2 m, those
// that can be reached on foot from where the map's own characters stand; and of these the topmost in each cell.
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/geometry.hpp"
#include "en/dk/heights.hpp"
#include "en/dk/land.hpp"
#include "en/dk/model.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/stop.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr double kCaveCell = 2;  // metres of a cell's side

// Metres, in the map's own frame. A cell's numbers count from the map's origin, eastward and northward: cell 0 begins
// there.
struct CaveFloor {
  static constexpr float kNone = std::numeric_limits<float>::infinity();
  struct Cell {
    std::int16_t row = 0, column = 0;
    float height = 0;
  };
  std::vector<Cell> cells;  // those that someone gets to, by row and then by column

  [[nodiscard]] float at(std::int64_t column, std::int64_t row) const noexcept;  // kNone where nobody does
};

// Gathers a map's surfaces and then finds the floor. Every surface counts that is gentle enough, whichever way it
// faces: which way a triangle's corners go round on a floor is taken from what the seeds stand on.
class CaveLayers {
 public:
  // The surfaces of the largest maps come to a few million.
  static constexpr std::size_t kMostLayers = 16'000'000;

  explicit CaveLayers(std::size_t most_layers = kMostLayers) : most_(most_layers) {}

  // False once there are too many: what follows is then left out. What lies farther than 8 km from the map's origin is
  // left out as well. `turn` is how many degrees the model is turned about the vertical, before it is moved. Which way
  // round that goes is not known (WHY§92), so its surfaces are gathered both ways, and find() asks the seeds.
  bool add(const Model& model, const Stand& stand, double turn = 0);

  struct Found {
    CaveFloor floor;
    std::uint32_t standing = 0;      // seeds with a floor under them, of the way that counts as a floor's
    std::uint32_t other_way = 0;     // and those with a surface of the other way
    std::uint32_t on_top = 0;        // of those standing, the ones whose own floor is what shows
    bool against_the_clock = false;  // which way that is: seen from above, from corner to corner
    // Seeds with a floor of a turned model under them, when a turn goes with the clock seen from above, and when it
    // goes against it. The way that more of them stand on is taken; without one, the turned models are left out.
    std::uint32_t turned_with = 0, turned_against = 0;
    [[nodiscard]] bool turns_known() const noexcept { return turned_with != turned_against; }
    std::uint64_t layers = 0, reached = 0;  // of the floor's way
  };
  // Seeds are where someone stands: within 2 m of a surface in its cell, the nearest. Uses up what was gathered.
  [[nodiscard]] Found find(std::span<const Point> seeds);

 private:
  struct Layer {
    std::uint32_t cell = 0;  // the row's number and the column's, 13 bits each; above them, the way its corners go
    float height = 0;
  };
  enum Turned : std::uint8_t { kUnturned, kWithClock, kAgainstClock };
  bool gather(const Model& model, const Stand& stand, double sine, double cosine, std::vector<Layer>& layers);

  std::vector<Layer> layers_[3];
  std::size_t most_;
  std::uint64_t work_left_ = 1ull << 30;
};

struct Cave {
  CaveLayers::Found found;
  PieceTally pieces;            // `left_out` holds the tilted, and the turned when nobody says which way they go
  std::uint32_t turned = 0;     // parts turned about the vertical alone
  std::uint32_t tilted = 0;     // and those turned in any other way
  std::uint32_t backdrops = 0;  // pieces wider than any hall: kilometres of rock or of water round everything
  float widest = 0;             // metres of the widest piece taken, and of the smallest backdrop; 0 for none
  float narrowest_backdrop = 0;
  std::uint32_t coarse = 0;     // pieces that stand for others from afar
  std::uint32_t seeds = 0;      // characters that stand somewhere, and the caller's own
  bool cut_short = false;
};

// `seeds` are places the caller knows people stand at, in the map's own frame: its resting places. The map's characters
// are taken from its placement file. A thread's work, as read_land: some hundred MiB for a large map.
// Faults: the placement file's; Stopped.
[[nodiscard]] proto::Expected<Cave, Fault> read_cave(const GameFiles& files, MapId map, std::span<const Point> seeds,
                                                     const StopToken& stop = {});

// Raises a sheet's samples by a cave's floor, whose map's origin stands at this place in the sheet's open world: the
// game's own conversion says where (WHY§78). A sample takes the topmost of the four cells round it.
void put_cave(SheetHeights& sheet, const CaveFloor& floor, double x, double y, double z);

// A map outside the open world, and where the game's conversion carries its origin: a cave under the ground, or a castle
// that stands on it, whose ground the open world's squares don't have.
struct MapPut {
  MapId map;
  double x = 0, y = 0, z = 0;
};
struct MapGround {
  Cave cave;                   // all but the floor's cells
  std::uint64_t cells = 0;     // there were
  std::optional<Fault> fault;  // why there is nothing of this map
};
// Puts the floors of these maps on a sheet, over the ground it has: where both have some, the higher shows. One map
// that can't be read keeps none of the others away. None when it was stopped, with the sheet as it was.
[[nodiscard]] std::optional<std::vector<MapGround>> put_maps(const GameFiles& files, Land& land,
                                                             std::span<const MapPut> puts, const StopToken& stop = {});

}  // namespace en::dk
