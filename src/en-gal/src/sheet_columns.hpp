#pragma once
// The search of a job's sheets (JOB-FILES.md, [seek] sheets; lodestar.hpp's TablesSheets): which fields of a sheet's
// rows hold numbers of texts, and of which table; which fields place a row in the world, by the rows near which the
// player stood; which hold numbers of event flags; and whether the lines spoken are rows of the sheet. A part of the tables' survey (lodestar_tables.cpp),
// which hands it the rows' addresses and the texts' ids as its own walk found them, and asks it for a share a step.
//
// It keeps counts and places. Of a row nothing else is told than its own id, where the player stood by it or a line
// was it, and the table and the length of the texts that its fields name: never a value of a field.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "en/gal/lodestar.hpp"

namespace en::gal::lodestar {

class SheetColumns {
 public:
  enum class Read : std::uint8_t { Ok, Refused, Cut };  // Cut: the step's share is used up; asked again at the next one
  // Bytes at an address; and the length of table `text`'s string for `id` in units (kNone: it has none).
  using Copy = std::function<Read(std::uint64_t at, std::span<std::byte> into)>;
  using Units = std::function<Read(std::uint32_t text, std::int32_t id, std::uint32_t& units)>;
  // The states of a thousand event flags, those of numbers group * 1000 on; Refused: the game keeps no such group.
  static constexpr std::size_t kGroupBytes = 125;
  using Flags = std::function<Read(std::uint32_t group, std::span<std::byte, kGroupBytes> states)>;
  struct Ways {
    Copy copy;
    Units units;
    Flags flags;  // none: no search for flags
  };

  static constexpr std::uint32_t kNone = 0xFFFF'FFFFu;
  static constexpr std::size_t kChunk = 0x4000, kMaxTexts = 512, kMaxArrivals = 32, kMaxLines = 64, kMaxRowBytes = 0x1000,
                               kFieldsTold = 24, kFieldsAnswered = 8, kPlacesTold = 32, kPlacesKept = 256, kRowsAnswered = 4,
                               kMaxGroups = 4096;
  static constexpr std::uint32_t kFlagRows = 16;  // rows read for their flags at a time
  static constexpr std::uint32_t kLeastHeld = 4;  // rows of a field that hold a text's number, for it to be told
  static constexpr float kNear = 300.0F;          // of a row's place from the player's, along each axis
  static constexpr float kSquare = 256.0F;        // a side of one of the open country's squares
  static constexpr std::uint32_t kLeastFlags = 8, kFewMisses = 8;  // different flags a field must hold; and numbers of
                                                                   // no flag, beyond which it must hold more flags

  struct Text {
    std::uint32_t entry = 0;                              // its number in the game's list
    std::vector<std::array<std::int32_t, 2>> spans;       // its groups' first and last ids, rising
  };
  struct Sheet {
    std::uint32_t entry = 0;                              // its number in the game's list
    std::uint64_t at = 0;                                 // the first row's bytes; the rows stand `step` bytes apart
    std::uint32_t step = 0;
    std::vector<std::uint32_t> ids;                       // the rows' own, rising; none: there is no such sheet
  };

  // A new pass's tables. What was counted is counted anew; the arrivals and the lines stay asked for.
  void begin(std::vector<Sheet> sheets, std::vector<Text> texts);
  // Where the player stood at a press: the map's number as the character has it, and the place in that map.
  void arrive(std::uint32_t press, std::uint32_t map, std::array<float, 3> pos);
  void line(std::uint32_t id);

  // One chunk of rows, one arrival by one sheet, or one answer. True: there is something new to tell.
  bool step(const Ways& ways);
  [[nodiscard]] TablesSheets told() const;

 private:
  struct Field {
    std::uint32_t nothing = 0, held = 0, other = 0;
    std::array<std::uint64_t, 16> seen{};                 // of 1024 bits, one by each different number held
    std::uint32_t set = 0, unset = 0, no_flag = 0;        // as numbers of event flags
    std::array<std::uint64_t, 16> flags{};                // likewise, by each different flag
    [[nodiscard]] bool no_flags() const noexcept { return no_flag > kFewMisses && no_flag > set + unset; }
  };
  struct State {
    Sheet sheet;
    std::uint32_t done = 0;                               // rows read
    bool failed = false;
    std::vector<Field> fields;
    std::vector<std::uint32_t> by;                        // fields by texts: the rows whose number is of that table
    std::vector<std::uint32_t> best;                      // the fields that hold texts, best first
    std::uint32_t flags_done = 0;                         // rows read for their flags
    std::vector<std::uint32_t> flags;                     // the fields that hold flags
  };
  struct Arrival {
    std::uint32_t press = 0, map = 0;
    std::array<float, 3> pos{};
  };
  struct Place {
    std::uint32_t map_at = 0, order = 0, pos_at = 0;
    std::uint32_t row = 0, rows = 0;                      // the nearest row's place, and how many were near
    float far = 0;
  };
  enum : std::uint32_t { kLine = 1, kArrival = 2 };
  // One row whose texts are to be told.
  struct Wanted {
    std::uint32_t what = 0, which = 0, sheet = 0, row = 0, behind = 0;
    std::size_t field = 0;
  };

  bool count(const Copy& copy, State& s);
  void rank(State& s) const;
  bool near(const Copy& copy);
  bool answer(const Ways& ways);
  bool flags(const Ways& ways, State& s);
  // The state of flag `id`: 1 set, 0 not set, kNone no such flag. False: cut.
  bool flag(const Flags& ask, std::uint32_t id, std::uint32_t& state);
  void line_rows(std::uint32_t id);

  std::vector<State> sheets_;
  std::vector<Text> texts_;
  std::vector<Arrival> arrivals_;
  std::vector<std::uint32_t> lines_;
  std::size_t next_arrival_ = 0, next_sheet_ = 0, next_line_ = 0;
  std::uint32_t row_ = 0;                                 // of the arrival's pass over a sheet
  std::vector<Place> places_;                             // likewise
  std::vector<Wanted> wanted_;
  std::size_t next_wanted_ = 0;
  std::vector<std::uint32_t> places_told_, answers_told_, lit_told_;
  struct Group {
    std::uint32_t number = 0;
    bool there = false;
    std::array<std::byte, kGroupBytes> states{};
  };
  std::vector<Group> groups_;                             // the groups of flags asked for, rising
  std::vector<std::byte> buf_;
  bool begun_ = false;
};

}  // namespace en::gal::lodestar
