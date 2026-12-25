#pragma once
// Where a map puts its pieces, its characters and the rest: the placement file, MSB (as the owner's
// files have it, in versions 73 and 74 alike: 0013 §12.3).
//
//   header     "MSB ", 1, 16, 0 for little-endian, 0, 1, 0xff
//   lists      one after the other, each with its version (73, or 74 in the expansion's maps), how many places follow,
//              where its name lies, the places of its records, and last the place of the next list, 0 after the last
//   a model    where its name lies, counted from the record, its type and its number within the type
//   a part     where its name lies, its number, its type, its number within the type, its model's place in the list of
//              models, then position, turn and scale, and where its other blocks lie: the third begins with the entity
//              number, and of a character the fourth holds two zeros, a number that is passed over, the character's row
//              and its talk's number. From 0x1c on the third is said to hold the numbers of up to eight groups that the part
//              belongs to: a lead, borne out when scripts name such numbers (0013 §15.11)
//
// The fourth block gave the same numbers as a reading of the same maps in another way: 543 characters of 543.
//
// The game still holds files of older versions. One this reader was never checked against is read only when the file
// itself bears the form out (`Placement::borne_out`), whatever its version.
// The events, the points and the routes are passed over. A part's own name is not read.
#include <array>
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
  // Reads a version this reader was never checked against as if it were a known one, borne out or not. What comes out
  // may be wrong: it is for a caller who wants to find out.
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
    // The groups that it belongs to, 0 for none; `cramped` when its block has no room for them.
    std::array<std::uint32_t, 8> groups = {};
    bool cramped = false;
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
  // What speaks for the reading. A record read in a wrong place would hardly give the next number of its type.
  std::uint32_t models_amiss = 0;  // whose number within their type isn't the next one of that type
  std::uint32_t parts_amiss = 0;   // likewise
  std::uint32_t strange = 0;       // characters (the types 2 and 10) whose model is none, or no character's by its name
  std::uint32_t characters = 0;    // models that are a character's by their name
  [[nodiscard]] bool borne_out() const noexcept { return models_amiss == 0 && parts_amiss == 0 && strange == 0; }
};

[[nodiscard]] bool looks_like_placement(std::span<const std::byte> file) noexcept;

// What the file says of its version, known or not; 0 when it is no placement file.
[[nodiscard]] std::uint32_t placement_version(std::span<const std::byte> file) noexcept;

// Faults: Malformed; Unsupported, for a byte order this reader doesn't know, or for a version it doesn't know in a file
// that doesn't bear the form out; TooLarge.
[[nodiscard]] proto::Expected<Placement, Fault> read_placement(std::span<const std::byte> file,
                                                               const PlacementLimits& limits = {});

}  // namespace en::dk
