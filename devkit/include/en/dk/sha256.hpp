#pragma once
// SHA-256 (FIPS 180-4), for the digests that an archive's index gives of its files.
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace en::dk {

class Sha256 {
 public:
  static constexpr std::size_t kBytes = 32;
  using Digest = std::array<std::byte, kBytes>;

  void add(std::span<const std::byte> bytes) noexcept;
  // The digest of all that was added. The object is spent afterwards.
  [[nodiscard]] Digest finish() noexcept;

 private:
  void block(const std::byte* p) noexcept;

  std::array<std::uint32_t, 8> state_ = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                         0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  std::array<std::byte, 64> held_{};
  std::uint64_t length_ = 0;
};

}  // namespace en::dk
