#pragma once
// What the answers of the reader's process have in common, whether they come from the game or from a file of the
// player's own.
#include <cstdint>
#include <span>
#include <string>

#include "en/dk/fault.hpp"
#include "en/dk/messages.hpp"

namespace en::dk::child {

// The word that the messages have for a fault.
[[nodiscard]] messages::Outcome word(FaultKind kind) noexcept;

// So much of a sound as one answer holds, from sample `from` on: each a signed number of 16 bits, low byte first.
[[nodiscard]] std::string some_of(std::span<const std::int16_t> all, std::uint32_t from);

}  // namespace en::dk::child
