#pragma once
// Why the devkit's reader could not do something (proposal 0013 §7): a kind and a few numbers. A Fault never holds a
// path, a name, a key or a byte of the game's data, so it may be printed and logged as it is.
#include <cstdint>
#include <string>

namespace en::dk {

enum class FaultKind : std::uint8_t {
  NotFound,     // no such file, archive or entry
  Busy,         // another program holds the file
  Io,           // a read failed
  Malformed,    // the bytes are not what their format says
  Damaged,      // an archive's index says something that cannot be, so whether it holds a file is not known
  TooLarge,     // past a limit
  Unsupported,  // well formed, and of a kind this reader does not read
  NoKey,        // no key found opens the archive
  NoOodle,      // the player's Oodle library is not there, or lacks its export
  Stopped,      // the caller asked to stop
};

struct Fault {
  FaultKind kind = FaultKind::Malformed;
  std::uint64_t at = 0;     // where: an offset in what was being read
  std::uint64_t value = 0;  // the number that was refused
  std::uint64_t bound = 0;  // the number it was held against; 0 for none

  friend constexpr bool operator==(const Fault&, const Fault&) = default;
};

[[nodiscard]] const char* to_string(FaultKind kind) noexcept;
// "too_large (at 16: 70000 against 65536)".
[[nodiscard]] std::string describe(const Fault& fault);

}  // namespace en::dk
