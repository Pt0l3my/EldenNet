#pragma once
// The map's check (proposal 0013 §12.3): do the readers of the map's files give, on the player's own copy, what the map
// research once measured with other tools (WHY§62 to §94)? It reads two squares of the open world, one underground map,
// the far view, the tiles with their masks, and the areas' images. What it answers holds numbers and fixed words only:
// no name, no path, and no corner, picture or place out of a file.
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/paths.hpp"
#include "en/dk/texture.hpp"
#include "faults.hpp"
#include "game_files.hpp"
#include "ground.hpp"
#include "say.hpp"
#include "script_check.hpp"

namespace en::dk::cmd {

// The models a map's placement file names as its own pieces, read one by one.
struct PieceCounts {
  std::uint64_t named = 0;
  std::uint64_t read = 0;
  std::uint64_t odd_names = 0;  // of no form that says where the model lies
  FaultCounts refused;
  std::uint64_t meshes = 0;
  std::uint64_t faulty_meshes = 0;
  std::optional<Fault> mesh_fault;  // the first, for the log
  std::uint64_t corners = 0;
  std::uint64_t triangles = 0;
  std::uint64_t coarser_sets = 0;  // of triangles, left out
  Span height;                     // of the corners, in each piece's own frame
};

// How the parts that place those pieces stand.
struct PlacedCounts {
  std::uint64_t parts = 0;
  std::uint64_t at_origin = 0;    // to the millimetre
  std::uint64_t near_origin = 0;  // within a metre of it
  std::uint64_t farther = 0;
  std::uint64_t as_numbered = 0;  // where the numbers in the piece's name put it, to a centimetre (WHY§92)
  std::uint64_t turned = 0;
  std::uint64_t scaled = 0;
};

inline constexpr std::size_t kPartTypes = 16;

struct MapCount {
  MapId map;
  std::optional<Fault> fault;  // the placement file's; nothing below was then read
  std::uint32_t version = 0;   // the placement file's
  std::uint64_t models = 0;
  std::uint64_t parts = 0;
  std::array<std::uint64_t, kPartTypes> by_type{};  // the last counts every type from there on
  PieceCounts pieces;
  PlacedCounts placed;
};

// The ground of an open-world square, seen from above in samples 4 m apart.
struct SquareCheck {
  MapId map;
  std::uint64_t samples = 0;
  std::uint64_t covered = 0;
  Span top;               // the topmost surface's height
  std::uint64_t edge_samples = 0;  // along the borders of its small tiles, 2 m apart
  Steps::Sum edges;       // where both sides have ground: the nearest surfaces of the two (WHY§90)
  Steps::Sum far;         // the far view's nearest surface against the topmost
  bool full = false;      // more triangles than were taken
};

// A small tile at a coarser level against its finest: the nearest surface of the one to the topmost of the other.
struct LevelCheck {
  MapId tile;
  std::uint8_t against = 0;  // the level, 1 or 2
  Steps::Sum steps;
};

struct ImageCount {
  std::uint8_t area = 0;
  std::uint64_t squares = 0;  // whose binder is there
  std::uint64_t images = 0;
  std::uint64_t odd = 0;      // of another size or kind than 256 by 256 in 24 bits
  FaultCounts refused;
  // How many different values each channel holds, over all of the area's first images and all of its second ones.
  std::array<std::array<std::uint64_t, 3>, 2> values{};  // red, green, blue
};

struct SheetCount {
  std::uint8_t sheet = 0, level = 0;
  std::uint64_t files = 0;
  std::uint64_t places = 0;
  // Against the sheet's mask file, for the levels it covers (WHY§73).
  std::uint64_t entries = 0;
  std::uint64_t existing = 0;       // that the game marks so
  std::uint64_t wanted = 0;         // every subset of each existing entry's pieces
  std::uint64_t there = 0;          // of them
  std::uint64_t left_over = 0;      // files that are no subset of their place's entry
  std::uint64_t left_over_places = 0;
};

// Whether unpacked tiles meet: how much the colours differ from one line of pixels to the next, within a tile and across
// the border of two. If the pixels and the tiles' order are right, a border is no greater step than any other. Rows are
// counted from below (WHY§62), so a tile's upper edge should meet the next row's lower one, and not the other way.
struct JoinCheck {
  struct Steps {
    std::uint64_t pairs = 0;   // lines compared
    std::uint64_t points = 0;  // pixels, those that are solid on both sides
    std::uint64_t total = 0;   // red, green and blue together
    // The mean step of a colour, in hundredths of one of the 255.
    [[nodiscard]] std::uint64_t mean() const noexcept { return points == 0 ? 0 : total * 100 / (points * 3); }
  };
  std::uint64_t tiles = 0;     // looked at: of level 0, each the variant with all of its place's pieces
  std::uint64_t decoded = 0;   // pictures, their neighbours among them
  FaultCounts refused;
  Steps inside, right, above, wrong_way;  // the last: the lower edge against the next row's upper one
  std::uint64_t micros = 0;    // spent on unpacking pixels
};

struct TileCheck {
  std::optional<Fault> fault;       // the list's, or the bytes' beside it
  std::optional<Fault> mask_fault;
  std::uint64_t files = 0;
  std::uint64_t odd_names = 0;
  std::uint64_t mask_files = 0;
  std::vector<SheetCount> sheets;
  // An even sample opened.
  std::uint64_t looked = 0;
  FaultCounts refused;
  std::uint64_t textures = 0;
  std::uint64_t same_name = 0;      // the texture's name is its file's
  std::uint64_t bytes = 0;          // of the images
  std::uint32_t most_levels = 0;
  struct Kind {
    PixelFormat format = PixelFormat::Other;
    std::uint32_t code = 0, width = 0, height = 0;
    std::uint64_t count = 0;
  };
  std::vector<Kind> kinds;          // the most met first, at most kMostKinds
  std::uint64_t other_kinds = 0;    // images of any further kind
  JoinCheck joins;
  static constexpr std::size_t kMostKinds = 16;
};

struct MapCheck {
  OpenGame const* game = nullptr;
  std::vector<MapCount> maps;
  std::vector<SquareCheck> squares;
  std::vector<LevelCheck> levels;
  std::vector<ImageCount> images;
  TileCheck tiles;
  std::vector<std::uint32_t> entities;  // of every part of the maps above, as they were met: never in a report
  std::optional<ScriptCheck> scripts;   // when any number is looked for in them
  std::uint64_t millis = 0;

  // Every file that was asked for was read. Whether the measures are those of the research is for the reader of the
  // report.
  [[nodiscard]] bool complete() const noexcept;
};

struct MapOptions {
  std::chrono::milliseconds tiles{60'000};  // the most time for opening tiles
  std::uint64_t most_tiles = 3'000;
  std::uint64_t most_joins = 200;           // tiles whose borders are compared
  std::uint64_t seed = 1;
  void (*tell)(Word what) = nullptr;  // is told what comes next
};

// The squares and the tiles within them that the research read, or others for a test.
struct MapSquare {
  MapId large, small;
  std::optional<MapId> middle;
  MapId far;
};
struct MapPlan {
  std::vector<MapSquare> squares;
  std::vector<MapId> others;                  // read whole, without a ground check
  std::vector<std::uint8_t> image_areas;
  std::uint8_t image_columns = 20, image_rows = 20;  // the squares asked for: the base map's reach column 14 and row 16
};
[[nodiscard]] MapPlan usual_plan();

[[nodiscard]] MapCheck check_map(const GameFiles& files, const MapPlan& plan, const MapOptions& options);
[[nodiscard]] TileCheck check_tiles(const GameFiles& files, const MapOptions& options);

[[nodiscard]] proto::Expected<std::string, gal::report::Problem> write_report(const MapCheck& check);

}  // namespace en::dk::cmd
