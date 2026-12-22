#pragma once
// Where a map puts its pieces, its characters and the rest: the placement file, MSB (a lead until `devkit map` has run
// on the owner's PC, O48; ER08 §4.1, and the map research read such files once, WHY§92).
//
//   header     "MSB ", 1, 16, 0 for little-endian, 0, 1, 0xff
//   lists      one after the other, each with its version (73), how many places follow, where its name lies, the places
//              of its records, and last the place of the next list, 0 after the last
//   a model    where its name lies, counted from the record, its type and its number
//   a part     where its name lies, its number, its type, its number within the type, its model's place in the list of
//              models, then position, turn and scale, and where its other blocks lie: the third begins with the entity
//              number
//
// The events, the points and the routes are passed over. A part's own name is not read.
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/geometry.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct PlacementLimits {
  std::uint32_t max_models = 20'000;
  std::uint32_t max_parts = 100'000;
  std::uint32_t max_name = 256;  // letters of a model's name
};

struct Placement {
  struct Model {
    std::uint32_t type = 0;
    std::string name;  // UTF-8
  };
  struct Part {
    std::uint32_t type = 0;   // the game's own number: 0 a piece of the map, 2 a character
    std::int32_t model = -1;  // its place in `models`, which is there, or -1 for none
    // As they are written: a number may be no finite one, and which way a turn goes is the caller's to know.
    Point position, turn, scale;
    std::uint32_t entity = 0;  // 0 for none
  };
  std::vector<Model> models;
  std::vector<Part> parts;
};

[[nodiscard]] bool looks_like_placement(std::span<const std::byte> file) noexcept;

// Faults: Malformed; Unsupported, for a byte order or a version this reader doesn't know; TooLarge.
[[nodiscard]] proto::Expected<Placement, Fault> read_placement(std::span<const std::byte> file,
                                                               const PlacementLimits& limits = {});

}  // namespace en::dk
