#pragma once
// A table of the game's text, FMG (a lead until `devkit text` has run on the owner's PC, O48; ER08 §4.1): numbers, each
// with a text or without one.
//
//   header     0, 0 for little-endian, 2, 0, the file's size, 1 for 16-bit letters, 0xff, 0, 0, how many groups, how
//              many places, 255, where the places lie, 0
//   groups     runs of numbers: the first one's place in the list of places, the first number, the last, 0
//   places     8 bytes a number: where its text lies, 0 for none
//
// A TextTable holds no copy of the file: its bytes must outlive it. The text is the game's: it is for the player's own
// screen, and never for a file, a log or a report.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct TextLimits {
  std::uint32_t max_numbers = 500'000;
  std::uint32_t max_letters = 32'768;  // of one text; the rest is left off
};

class TextTable {
 public:
  enum class Has : std::uint8_t { NoNumber, NoText, Text };

  // Faults: Malformed; Unsupported, for a byte order or a version this reader doesn't know; TooLarge.
  [[nodiscard]] static proto::Expected<TextTable, Fault> open(std::span<const std::byte> file,
                                                              const TextLimits& limits = {});

  [[nodiscard]] std::uint32_t numbers() const noexcept { return numbers_; }
  [[nodiscard]] std::uint32_t without_text() const noexcept { return without_; }
  [[nodiscard]] Has has(std::int32_t number) const noexcept;
  // The text as UTF-8, empty when the text itself is; none when the table has no such number or no text for it.
  [[nodiscard]] std::optional<std::string> text(std::int32_t number) const;
  // Hands `take` every number, the lowest first.
  template <class Take>
  void each(const Take& take) const {
    for (const Group& g : groups_) {
      for (std::int64_t n = g.first; n <= g.last; ++n) take(static_cast<std::int32_t>(n));
    }
  }

 private:
  struct Group {
    std::int32_t first = 0, last = 0;
    std::uint32_t place = 0;
  };
  [[nodiscard]] std::uint64_t place_of(std::int32_t number, bool& there) const noexcept;

  std::span<const std::byte> all_;
  std::vector<Group> groups_;  // by their first number; none reaches into the next
  std::uint64_t places_at_ = 0;
  std::uint32_t numbers_ = 0, without_ = 0, max_letters_ = 0;
};

}  // namespace en::dk
