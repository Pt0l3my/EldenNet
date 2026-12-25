// Whether a save carries a change made to the game's own sheets in memory (O268 b; docs/ops/spikes/2026-12-25-
// first-writes.md §3.4). The game's save holds a packed and sealed copy of those sheets. A trial changes one number
// of one row, lets the game save, and this tells whether that copy is still the one it was: "the same", "not the
// same", or that it could not be told. Nothing else of a save is looked at, kept or told: no size, no place, no byte.
//
// Pure, and by the bytes alone: the sealed copy is found as the longest stretch of a save in which every value of a
// byte comes about as often as any other, as only sealed or packed bytes do. A character's own part never looks so
// for long. So nothing about the file's layout has to be known or right.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace en::launcher {

inline constexpr std::size_t kSealedBlock = 4096;            // looked at as a whole
inline constexpr std::size_t kSealedLeast = 512 * 1024;      // a shorter stretch is not the sheets' copy
inline constexpr std::size_t kSaveMost = 64 * 1024 * 1024;   // a larger file is not read

// Where the sealed copy lies in a save; nothing where no stretch is long enough or a second one is as long.
struct SealedPart {
  std::size_t at = 0, size = 0;
  friend constexpr bool operator==(const SealedPart&, const SealedPart&) = default;
};
[[nodiscard]] std::optional<SealedPart> find_sealed(std::span<const std::byte> save) noexcept;

enum class SavesTold : std::uint8_t { Same, NotTheSame, NotTold };
[[nodiscard]] SavesTold compare_sealed(std::span<const std::byte> before, std::span<const std::byte> after) noexcept;
// "the same", "not the same", "not told": all that a report, a log or the console ever says of it.
[[nodiscard]] std::string_view said(SavesTold told) noexcept;

}  // namespace en::launcher
