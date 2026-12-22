#pragma once
// Where a map puts its pieces, its characters and the rest: the placement file, MSB (as the owner's
// files have it, in versions 73 and 74 alike: 0013 §12.3).
//
//   header     "MSB ", 1, 16, 0 for little-endian, 0, 1, 0xff
//   lists      one after the other, each with its version (73, or 74 in the expansion's maps), how many places follow,
//              where its name lies, the places of its records, and last the place of the next list, 0 after the last
//   a model    where its name lies, counted from the record, its type and its number
//   a part     where its name lies, its number, its type, its number within the type, its model's place in the list of
//              models, then position, turn and scale, and where its other blocks lie: the third begins with the entity
//              number, and of a character the fourth holds two zeros, a number that is passed over, the character's row
//              and its talk's number
//
// The fourth block gave the same numbers as a reading of the same maps in another way: 543 characters of 543.
// The events, the points and the routes are passed over. A part's own name is not read.
#include <cstddef>
#include <cstdint>
#include <optional>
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
  // Reads a version this reader was never checked against as if it were a known one. What comes out may be wrong: it is
  // for a caller who wants to find out.
  bool any_version = false;
};

struct Placement {
  struct Model {
    std::uint32_t type = 0;
    std::string name;  // UTF-8
  };
  // As they are written: -1 or 0 may stand for none.
  struct Character {
    std::int32_t row = 0;   // in the table of characters
    std::int32_t talk = 0;  // its conversation
    bool odd = false;       // the block doesn't begin with two zeros, so it may be no such block
    friend constexpr bool operator==(const Character&, const Character&) = default;
  };
  struct Part {
    std::uint32_t type = 0;   // the game's own number: 0 a piece of the map, 2 a character, 10 one set aside
    std::int32_t model = -1;  // its place in `models`, which is there, or -1 for none
    // As they are written: a number may be no finite one, and which way a turn goes is the caller's to know.
    Point position, turn, scale;
    std::uint32_t entity = 0;  // 0 for none
    std::optional<Character> character;  // of the types 2 and 10, when the part has the block
  };
  std::uint32_t version = 0;  // the first list's
  std::vector<Model> models;
  std::vector<Part> parts;
};

[[nodiscard]] bool looks_like_placement(std::span<const std::byte> file) noexcept;

// What the file says of its version, known or not; 0 when it is no placement file.
[[nodiscard]] std::uint32_t placement_version(std::span<const std::byte> file) noexcept;

// Faults: Malformed; Unsupported, for a byte order or a version this reader doesn't know; TooLarge.
[[nodiscard]] proto::Expected<Placement, Fault> read_placement(std::span<const std::byte> file,
                                                               const PlacementLimits& limits = {});

}  // namespace en::dk
