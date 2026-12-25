#pragma once
// The RSA public operation (PKCS #1 v2.2, RFC 8017 §5.1.1 and §5.2.2), which opens the index of each of the game's
// archives. It cannot sign or encrypt for anyone: there is no private key here and no way to make one.
//
// A PublicKey is a key found in the player's own executable (keys.hpp). It has no way to read, print or copy out its
// numbers (O75: archive keys are used, never stored, printed or logged), and wipes them when it goes.
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "en/dk/fault.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// The exponents the trial tries (trial.hpp), and every other.
enum class Exponent : std::uint8_t { E3, E5, E17, E257, E65537, Other };

class PublicKey {
 public:
  static constexpr std::size_t kMaxLimbs = 64;                   // 4,096 bits
  static constexpr std::size_t kMaxBlockBytes = 8 * kMaxLimbs;

  // From a modulus of 1,024, 2,048, 3,072 or 4,096 bits, its most significant byte first and with no zero before it,
  // and an exponent of any size up to the modulus's, written the same way. Refused: another length, an even modulus, an
  // exponent that is even, below 3 or not below the modulus.
  [[nodiscard]] static proto::Expected<PublicKey, Fault> make(std::span<const std::byte> modulus,
                                                              std::span<const std::byte> exponent) noexcept;
  [[nodiscard]] static proto::Expected<PublicKey, Fault> make(std::span<const std::byte> modulus,
                                                              std::uint64_t exponent) noexcept;

  PublicKey(PublicKey&& other) noexcept;
  PublicKey& operator=(PublicKey&& other) noexcept;
  PublicKey(const PublicKey&) = delete;
  PublicKey& operator=(const PublicKey&) = delete;
  ~PublicKey();

  [[nodiscard]] std::size_t block_bytes() const noexcept { return 8 * limbs_; }
  [[nodiscard]] Exponent exponent() const noexcept;
  [[nodiscard]] bool same_as(const PublicKey& other) const noexcept;

  // in^e mod n, both as numbers of block_bytes() bytes, the most significant first. False, with `out` unspecified,
  // when a size is another, or when `in` is not below the modulus and so was not made with this key.
  [[nodiscard]] bool open(std::span<const std::byte> in, std::span<std::byte> out) const noexcept;

 private:
  PublicKey() noexcept = default;
  void clear() noexcept;

  std::array<std::uint64_t, kMaxLimbs> modulus_{};
  std::array<std::uint64_t, kMaxLimbs> exponent_{};
  std::array<std::uint64_t, kMaxLimbs> square_{};  // 2^(128 limbs) mod n
  std::uint64_t inverse_ = 0;                      // -1/n mod 2^64
  std::size_t limbs_ = 0;
};

}  // namespace en::dk
