#pragma once
// The SHA-256 of what comes in pieces, a file of any size: the same code as the safety list's (speech/sha256.hpp).
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace en::core {

class Sum {
 public:
  void add(std::string_view piece);
  // Of all that was added; nothing is added afterwards. As it is, or as 64 digits of lower-case hex.
  [[nodiscard]] std::array<std::uint8_t, 32> end();
  [[nodiscard]] std::string hex();

 private:
  std::array<std::uint32_t, 8> h_ = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                     0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  std::array<std::uint8_t, 64> rest_{};  // what doesn't fill a block yet
  std::size_t resting_ = 0;
  std::uint64_t bytes_ = 0;
};

}  // namespace en::core
