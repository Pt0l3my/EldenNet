#include "told.hpp"

#include <algorithm>
#include <cstddef>

namespace en::dk::child {

using messages::Outcome;

Outcome word(FaultKind kind) noexcept {
  switch (kind) {
    case FaultKind::NotFound: return Outcome::NotFound;
    case FaultKind::Busy: return Outcome::Busy;
    case FaultKind::Io: return Outcome::Io;
    case FaultKind::Malformed: return Outcome::Malformed;
    case FaultKind::Damaged: return Outcome::Damaged;
    case FaultKind::TooLarge: return Outcome::TooLarge;
    case FaultKind::Unsupported: return Outcome::Unsupported;
    case FaultKind::NoKey: return Outcome::NoKey;
    case FaultKind::NoOodle: return Outcome::NoOodle;
    case FaultKind::Stopped: return Outcome::Stopped;
  }
  return Outcome::Failed;
}

std::string some_of(std::span<const std::int16_t> all, std::uint32_t from) {
  const std::size_t at = std::min<std::size_t>(from, all.size());
  const auto some = all.subspan(at, std::min(all.size() - at, std::size_t{messages::kMostSamplesAtOnce}));
  std::string out;
  out.reserve(some.size() * 2);
  for (const std::int16_t sample : some) {
    const auto n = static_cast<std::uint16_t>(sample);
    out += static_cast<char>(n & 0xff), out += static_cast<char>(n >> 8);
  }
  return out;
}

}  // namespace en::dk::child
