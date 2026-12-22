#pragma once
// The key trial (proposal 0013 §5): when neither usual form holds a key, every number of 2,048 bits written plainly in
// the executable is tried on one index's first block, with the exponents 3, 5, 17, 257 and 65537. It is a search for a
// person to run once, a library of its own (en_devkit_trial) that only the `devkit keys` command links: EldenNet in the
// game and its launcher never run it.
//
// A window of 256 bytes, at every byte of the file and in either byte order, is tried only if it can be such a key:
//   shaped    2,048 bits long and odd
//   varied    no byte value more than 12 times: 256 bytes drawn evenly break this about once in 80 million, and code
//             and tables break it nearly always
//   coprime   no prime factor below 256: a real modulus has two large ones and no other
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/rsa.hpp"
#include "en/dk/stop.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

inline constexpr std::size_t kTrialBytes = 256;

enum class NumberOrder : std::uint8_t { Big, Little };  // the most significant byte first, or last

// A window whose number opens the index's first blocks. Where it lies stays in memory: no report or log says it.
struct TrialHit {
  std::uint64_t at = 0;
  NumberOrder order = NumberOrder::Big;
  std::uint32_t exponent = 0;
  friend constexpr bool operator==(const TrialHit&, const TrialHit&) = default;
};

struct TrialCounts {
  std::uint64_t windows = 0;  // places in the file, each holding two numbers
  std::uint64_t shaped = 0;   // numbers from here on
  std::uint64_t varied = 0;
  std::uint64_t coprime = 0;  // and so tried
  std::uint64_t chance = 0;   // that opened the first block, with any of the exponents
  friend constexpr bool operator==(const TrialCounts&, const TrialCounts&) = default;
  TrialCounts& operator+=(const TrialCounts& o) noexcept {
    windows += o.windows;
    shaped += o.shaped;
    varied += o.varied;
    coprime += o.coprime;
    chance += o.chance;
    return *this;
  }
};

struct TrialResult {
  std::vector<TrialHit> hits;
  TrialCounts counts;
  bool stopped = false;  // the caller asked to stop before the end
};

// Tries the windows that begin at [begin, end) of the file on the index (its stored bytes), in one byte order or both.
// Callers split a file into ranges to use several threads; the function itself starts none.
[[nodiscard]] TrialResult try_windows(std::span<const std::byte> file, std::uint64_t begin, std::uint64_t end,
                                      std::span<const std::byte> index, std::optional<NumberOrder> only = {},
                                      StopToken stop = {});

// The key a hit found, taken from the file again. Faults: NotFound for a place past the end, and PublicKey::make's.
[[nodiscard]] proto::Expected<PublicKey, Fault> key_of(std::span<const std::byte> file, const TrialHit& hit) noexcept;

}  // namespace en::dk
