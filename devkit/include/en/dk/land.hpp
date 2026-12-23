#pragma once
// The ground of an open world, out of the player's game: every piece of land under a sheet of the map (0013 §14).
//
// The pieces are those of the 1 km squares, the coarsest of the three levels the game keeps, whose ground lies within
// centimetres of the finest (WHY§90, WHY§92). Each stands where its square's placement file puts it. Where a square has
// no ground, because the land there is made of other models, the far view's piece fills in, coarse as it is.
#include <cstdint>
#include <optional>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/heights.hpp"
#include "en/dk/stop.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct PieceTally {
  std::uint32_t maps = 0;           // placement files read
  std::uint32_t maps_refused = 0;   // there, and not readable
  std::uint32_t pieces = 0;         // models read
  std::uint32_t pieces_refused = 0;
  std::uint32_t meshes_refused = 0; // of the models read
  std::uint32_t placed = 0;         // the parts that put a piece somewhere
  std::uint32_t left_out = 0;       // of them, turned ones and those that stand nowhere
  std::optional<Fault> fault;       // the first
};

// What a tile's samples are made of, at level 0: 65 by 65 of them, the edges shared with the tiles beside it.
struct TileGround {
  std::uint16_t squares = 0, afar = 0, none = 0;  // the squares' own ground, the far view's, and neither
};

struct Land {
  SheetHeights heights;
  PieceTally squares, afar;  // the 1 km squares' own pieces, and the far view's
  std::uint64_t from_squares = 0, from_afar = 0;  // samples with ground, at level 0
  std::vector<TileGround> tiles;              // of every tile of the sheet, row by row from the north
  bool cut_short = false;                     // more triangles than a sheet of the game has: some were left out
};

// About a hundred files are opened and some three thousand models, a few hundred MiB unpacked, one at a time: work for
// a thread of its own. `stop` is asked before every model.
// Faults: Unsupported, for a sheet that is no open world's; Stopped; the first square's, when none could be read, and
// NotFound when there is none. A piece that can't be read is counted and passed over.
[[nodiscard]] proto::Expected<Land, Fault> read_land(const GameFiles& files, std::uint32_t sheet,
                                                     const StopToken& stop = {});

}  // namespace en::dk
