#pragma once
// The binders with a character's movements, gone through one after the other (en/dk/movements.hpp, en/dk/turns.hpp).
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "en/dk/bnd4.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/paths.hpp"

namespace en::dk {

class MovementBinders {
 public:
  MovementBinders(const GameFiles& files, std::uint16_t character) : files_(files), character_(character) {}

  // NotFound when none is there, or a fault of looking them up.
  std::optional<Fault> look() {
    for (std::uint8_t place = 0; place < kMovementPlaces; ++place) {
      const auto there = files_.find(character_movements_path(character_, place));
      if (!there && there.error().kind != FaultKind::NotFound) return there.error();
      if (there) there_.push_back(place);
    }
    if (there_.empty()) return Fault{FaultKind::NotFound};
    return std::nullopt;
  }
  [[nodiscard]] const std::vector<std::uint8_t>& there() const noexcept { return there_; }

  // `take` gets each file with its name, `fault` why a binder can't be read.
  template <class Take, class Unread>
  void each(const Take& take, const Unread& fault) const {
    for (const std::uint8_t place : there_) {
      const auto bytes = files_.read(character_movements_path(character_, place));
      const auto binder = bytes ? open_binder(*bytes) : proto::Expected<Binder, Fault>(proto::Unexpected(bytes.error()));
      if (!binder) {
        fault(binder.error());
        continue;
      }
      for (const Binder::File& f : binder->files()) take(f, binder->name(f));
    }
  }

 private:
  const GameFiles& files_;
  std::uint16_t character_;
  std::vector<std::uint8_t> there_;
};

// Where the seven numbers of a movement packed by curves stand in its file, and how many milliseconds they say; nothing
// when they stand nowhere, or in two places that say different things.
struct PackedNumbers {
  std::uint64_t at = 0;
  std::uint32_t lasts = 0;
};
[[nodiscard]] std::optional<PackedNumbers> packed_numbers(std::span<const std::byte> file) noexcept;

}  // namespace en::dk
