#pragma once
// Which of the movements that a caller names a character's body has, and how long they last (0013 §26; DataPiler DP66).
// Numbers alone, of the movements asked about: no list of what a body has besides, and nothing of how it moves.
//
// A movement is a file of its own in the character's binders, told by its name; a table in the same binders has an entry
// for each that the game can play. An entry may have no file of its own and take another's. How the tables and the files
// are laid out are leads, and the counts beside the answer bear them out or not.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/game_files.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct Movement {
  enum class Entry : std::uint8_t {
    None,     // no table has it
    Own,      // it stands for itself
    Takes,    // it moves as another does
    Another,  // it is another altogether
    Unclear,  // it is there, and not laid out as an entry is
  };
  std::uint32_t number = 0;
  bool file = false;                       // a file of its own
  Entry entry = Entry::None;
  std::optional<std::uint32_t> lasts;      // milliseconds: its own file's, or that of the one it takes
  bool by_other = false;                   // of the one it takes
  friend bool operator==(const Movement&, const Movement&) = default;
};

struct Movements {
  std::uint32_t binders = 0;       // of the character's movements, that are there
  std::uint32_t split = 0;         // of them, those that one is split into, and
  std::uint32_t by_set = 0;        // those that are split by their sets
  std::uint32_t unread = 0;        // of them all, those that can't be read
  std::optional<Fault> why;        // the first of them
  std::uint32_t files = 0;         // of movements in these binders
  std::uint32_t agree = 0;         // of them, those whose number in the binder is the name's
  std::uint32_t tables = 0;
  std::uint32_t tables_amiss = 0;  // that can't be read, or whose set isn't told by their name
  std::uint64_t entries = 0;       // in the tables that can
  std::uint32_t looked = 0;        // files opened for how long they last, and
  std::uint32_t silent = 0;        // of these, those that don't say it as is known here
  std::vector<Movement> found;     // one for each number asked for, in that order
};

// NotFound when none of the character's binders is there; or a fault of looking them up.
[[nodiscard]] proto::Expected<Movements, Fault> find_movements(const GameFiles& files, std::uint16_t character,
                                                               std::span<const std::uint32_t> wanted);

// One table: the entries for the numbers `wanted`, where `set` stands for the table's own millions.
struct MovementTable {
  struct Of {
    std::uint32_t number = 0;
    Movement::Entry entry = Movement::Entry::None;
    std::uint32_t other = 0;  // the one it takes, or is
  };
  std::uint32_t version = 0;
  std::uint32_t entries = 0;  // in all
  std::vector<Of> found;
};
[[nodiscard]] bool looks_like_movement_table(std::span<const std::byte> file) noexcept;
// Faults: Malformed; Unsupported, for one with short places.
[[nodiscard]] proto::Expected<MovementTable, Fault> read_movement_table(std::span<const std::byte> file, std::uint32_t set,
                                                                        std::span<const std::uint32_t> wanted);

// How long a movement's file lasts, in milliseconds, where it says so at one place alone.
[[nodiscard]] std::optional<std::uint32_t> movement_length(std::span<const std::byte> file) noexcept;

}  // namespace en::dk
