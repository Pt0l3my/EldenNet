#pragma once
// AES-128 decryption, block by block with nothing chained between blocks (FIPS 197; ECB in SP 800-38A §6.1): how the
// game's archives are said to encrypt parts of their files (ER08 §4.1). There is no encryption here.
//
// An AesKey is a file's key out of its archive's index. As with a PublicKey, it can't be read, printed or copied out,
// and it is wiped when it goes (O75).
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace en::dk {

class AesKey {
 public:
  static constexpr std::size_t kBytes = 16;  // of a key, and of a block

  explicit AesKey(std::span<const std::byte, kBytes> key) noexcept;
  AesKey(AesKey&& other) noexcept;
  AesKey& operator=(AesKey&& other) noexcept;
  AesKey(const AesKey&) = delete;
  AesKey& operator=(const AesKey&) = delete;
  ~AesKey();

  // Decrypts whole blocks in place. False, with the bytes as they were, when the size is not a multiple of 16.
  [[nodiscard]] bool decrypt(std::span<std::byte> blocks) const noexcept;

 private:
  std::array<std::uint32_t, 44> round_{};  // for decryption, in the order in which they are used
};

}  // namespace en::dk
