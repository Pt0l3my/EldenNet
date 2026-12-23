#pragma once
// What EldenNet's dashboard and the devkit's reader say to each other (proposal 0013 §13): the reader runs in a process
// of its own, eldennet-devkit.exe, and the two talk over a pipe each way. Both sides link this library, so that they
// read and write by one text of the rules. It holds nothing of the reader.
//
// A message is two lengths of four bytes, low byte first, then the head and the body. The head is one JSON object of
// words of ours, whole numbers and booleans, written in one way only. All that is the player's or the game's is in the
// body: the executable's path, a text, a picture. Neither side trusts the other: whatever breaks a rule is Broken, and
// whoever reads it ends the talk.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "en/proto/expected.hpp"

namespace en::dk::messages {

inline constexpr std::uint32_t kVersion = 1;                 // raised with every change to what stands below
inline constexpr std::size_t kMostHead = std::size_t{16} << 10;
inline constexpr std::size_t kMostAsked = std::size_t{128} << 10;  // the body of a question
inline constexpr std::size_t kMostAnswered = std::size_t{1} << 20;  // the body of an answer
inline constexpr std::size_t kMostWaiting = 16;              // questions without their answer, at any time
inline constexpr std::size_t kMostTables = 400;              // in one answer
inline constexpr std::size_t kMostLabel = 64;
inline constexpr std::array<std::uint32_t, 3> kPlaces = {41, 31, 9};  // columns, and rows, of each level of a map
inline constexpr std::size_t kTileSide = 256;                // pixels
inline constexpr std::size_t kTileBytes = kTileSide * kTileSide * 4;

// How something went: well, or the kind of fault (proposal 0013 §7), or a fault of the reader's own.
enum class Outcome : std::uint8_t {
  Ok, NotFound, Busy, Io, Malformed, Damaged, TooLarge, Unsupported, NoKey, NoOodle, Stopped, Failed
};
[[nodiscard]] std::string_view to_string(Outcome outcome) noexcept;  // "ok", "not_found" and so on

enum class Map : std::uint8_t { Base, Under, Expansion };
enum class Binder : std::uint8_t { Items, Menus };

// ---- Questions. `id` is the asker's own number for one, from 1 on; its answer has the same.

struct Open {  // the first message, and only that; answered by Ready, or by a Fault with the id 0
  std::string executable;  // the full path, as UTF-8
  friend bool operator==(const Open&, const Open&) = default;
};
struct Check {  // the install's self-test
  std::uint32_t id = 0;
  friend bool operator==(const Check&, const Check&) = default;
};
struct Maps {  // which maps there are
  std::uint32_t id = 0;
  friend bool operator==(const Maps&, const Maps&) = default;
};
struct Tile {  // one tile's picture
  std::uint32_t id = 0;
  Map map = Map::Base;
  std::uint32_t level = 0, column = 0, row = 0;  // the column and the row from the top left, below kPlaces[level]
  friend bool operator==(const Tile&, const Tile&) = default;
};
struct Tables {  // the text tables of a binder
  std::uint32_t id = 0;
  Binder binder = Binder::Items;
  friend bool operator==(const Tables&, const Tables&) = default;
};
struct Text {  // one text
  std::uint32_t id = 0;
  Binder binder = Binder::Items;
  std::int32_t table = 0, number = 0;  // a table's is never below 0
  friend bool operator==(const Text&, const Text&) = default;
};
using Question = std::variant<Open, Check, Maps, Tile, Tables, Text>;

// ---- Answers.

struct Ready {
  std::string label;  // the build's; another than the asker's own means two packages mixed
  std::optional<std::array<std::uint32_t, 4>> game;  // the executable's file version
  std::uint32_t archives = 0, usable = 0;
  Outcome oodle = Outcome::Failed;
  bool lowered = false;  // whether the reader could give up its right to write (§13.2)
  friend bool operator==(const Ready&, const Ready&) = default;
};
// What the tools need, a file of each kind tried.
enum class Part : std::uint8_t { Masks, Tiles, Tile, Items, Menus, Placement, Model };
inline constexpr std::size_t kParts = 7;
struct Checked {
  std::uint32_t id = 0;
  std::array<Outcome, kParts> parts{};  // by Part
  std::uint32_t millis = 0;
  friend bool operator==(const Checked&, const Checked&) = default;
};
struct MapsFound {  // how many places of the finest level have a tile; 0 for a map that isn't there
  std::uint32_t id = 0, base = 0, under = 0, expansion = 0;
  friend bool operator==(const MapsFound&, const MapsFound&) = default;
};
struct TileDrawn {
  std::uint32_t id = 0;
  std::uint32_t seen = 0;  // pixels that are map
  std::string pixels;      // kTileBytes of red, green, blue and alpha, row by row from the top; none when seen is 0
  friend bool operator==(const TileDrawn&, const TileDrawn&) = default;
};
struct TablesFound {
  struct Table {
    std::int32_t table = 0;
    std::uint32_t numbers = 0, texts = 0;
    friend bool operator==(const Table&, const Table&) = default;
  };
  std::uint32_t id = 0;
  std::uint32_t refused = 0;  // files in the binder that are no table the reader knows
  std::vector<Table> tables;
  friend bool operator==(const TablesFound&, const TablesFound&) = default;
};
struct TextFound {
  enum class Has : std::uint8_t { NoNumber, NoText, Text };
  std::uint32_t id = 0;
  Has has = Has::NoNumber;
  std::optional<std::int32_t> before, after;  // the nearest numbers with a text; none at the table's end
  std::string text;                           // UTF-8; it may be empty with Has::Text
  friend bool operator==(const TextFound&, const TextFound&) = default;
};
struct Fault {
  std::uint32_t id = 0;
  Outcome why = Outcome::Failed;  // never Ok
  friend bool operator==(const Fault&, const Fault&) = default;
};
using Answer = std::variant<Ready, Checked, MapsFound, TileDrawn, TablesFound, TextFound, Fault>;

// ---- A message's bytes.

struct Lengths {
  std::size_t head = 0, body = 0;
};
inline constexpr std::size_t kLengthsBytes = 8;

// The rule that was broken: a word for a log.
enum class Broken : std::uint8_t {
  HeadLength,  // none, or past the limit
  BodyLength,  // past the limit, or not what the head asks for
  NotOurs,     // no JSON object as this library writes one
  Word,        // a word that isn't known
  Fields,      // one missing, one too many, or one of another kind
  Range,       // a number outside its range
  Body,        // no UTF-8, or an empty path
};
[[nodiscard]] std::string_view to_string(Broken broken) noexcept;

[[nodiscard]] proto::Expected<Lengths, Broken> question_lengths(const std::array<char, kLengthsBytes>& bytes) noexcept;
[[nodiscard]] proto::Expected<Lengths, Broken> answer_lengths(const std::array<char, kLengthsBytes>& bytes) noexcept;

[[nodiscard]] proto::Expected<Question, Broken> read_question(std::string_view head, std::string_view body);
[[nodiscard]] proto::Expected<Answer, Broken> read_answer(std::string_view head, std::string_view body);

// The whole message, its lengths first, for one write. What is given has to be within the rules above: a message that
// its reader would refuse is written all the same, and refused there.
[[nodiscard]] std::string bytes_of(const Question& question);
[[nodiscard]] std::string bytes_of(const Answer& answer);

[[nodiscard]] std::uint32_t id_of(const Question& question) noexcept;  // 0 for Open
[[nodiscard]] std::uint32_t id_of(const Answer& answer) noexcept;      // 0 for Ready

}  // namespace en::dk::messages
