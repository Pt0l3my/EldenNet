#pragma once
// en_devkit's whole numbers of a fixed size, and Montgomery's multiplication over an odd modulus: what the RSA public
// operation (rsa.cpp) and the key trial (trial.cpp) need, and nothing more. Numbers are arrays of 64-bit limbs, the
// least significant first. Nothing here is constant-time: a public key opens a file here and protects no secret, and a
// mistake shows as a failed check. The one 128-bit product is the compiler's __int128, multiplied and added only: no
// 128-bit division, which the clang-cl build has no library for.
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace en::dk::big {

__extension__ typedef unsigned __int128 u128;  // NOLINT(modernize-use-using): __extension__ needs a typedef

template <std::size_t L>
using Limbs = std::array<std::uint64_t, L>;

// Writes zeros the compiler keeps, over a key's numbers and what they opened.
inline void wipe(void* data, std::size_t size) noexcept {
  volatile unsigned char* p = static_cast<volatile unsigned char*>(data);
  while (size-- != 0) *p++ = 0;
}

template <std::size_t L>
inline void wipe(Limbs<L>& a) noexcept {
  wipe(a.data(), sizeof(a));
}

// a >= b.
template <std::size_t L>
constexpr bool at_least(const Limbs<L>& a, const Limbs<L>& b) noexcept {
  for (std::size_t i = L; i-- != 0;) {
    if (a[i] != b[i]) return a[i] > b[i];
  }
  return true;
}

// a - b, with the borrow out of the top.
template <std::size_t L>
constexpr std::uint64_t subtract(Limbs<L>& r, const Limbs<L>& a, const Limbs<L>& b) noexcept {
  std::uint64_t borrow = 0;
  for (std::size_t i = 0; i < L; ++i) {
    const u128 d = static_cast<u128>(a[i]) - b[i] - borrow;
    r[i] = static_cast<std::uint64_t>(d);
    borrow = static_cast<std::uint64_t>(d >> 64) & 1;
  }
  return borrow;
}

// 2a, with the bit out of the top.
template <std::size_t L>
constexpr std::uint64_t twice(Limbs<L>& r, const Limbs<L>& a) noexcept {
  std::uint64_t carry = 0;
  for (std::size_t i = 0; i < L; ++i) {
    const std::uint64_t v = a[i];
    r[i] = (v << 1) | carry;
    carry = v >> 63;
  }
  return carry;
}

// Bytes as a number, the most significant byte first, and back. `bytes` is at most 8 L long; a shorter one is padded
// with zeros on the left.
template <std::size_t L>
constexpr void from_big_endian(Limbs<L>& r, std::span<const std::byte> bytes) noexcept {
  r.fill(0);
  const std::size_t n = bytes.size() < 8 * L ? bytes.size() : 8 * L;
  for (std::size_t i = 0; i < n; ++i) {
    r[i / 8] |= static_cast<std::uint64_t>(bytes[bytes.size() - 1 - i]) << (8 * (i % 8));
  }
}
template <std::size_t L>
constexpr void from_little_endian(Limbs<L>& r, std::span<const std::byte> bytes) noexcept {
  r.fill(0);
  const std::size_t n = bytes.size() < 8 * L ? bytes.size() : 8 * L;
  for (std::size_t i = 0; i < n; ++i) r[i / 8] |= static_cast<std::uint64_t>(bytes[i]) << (8 * (i % 8));
}
template <std::size_t L>
constexpr void to_big_endian(std::span<std::byte> bytes, const Limbs<L>& a) noexcept {
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    const std::size_t at = bytes.size() - 1 - i;
    bytes[at] = i / 8 < L ? static_cast<std::byte>((a[i / 8] >> (8 * (i % 8))) & 0xff) : std::byte{0};
  }
}

// -1/n mod 2^64, for an odd n: Newton's steps, each doubling the number of correct bits from the 3 that n itself has.
constexpr std::uint64_t negative_inverse(std::uint64_t n) noexcept {
  std::uint64_t x = n;
  for (int i = 0; i < 5; ++i) x *= 2 - n * x;
  return ~x + 1;
}

// a b / 2^(64 L) mod n (Montgomery's product, operand scanning), for a and b below an odd n; `inverse` is
// negative_inverse(n[0]). r may be a or b.
template <std::size_t L>
inline void montgomery(Limbs<L>& r, const Limbs<L>& a, const Limbs<L>& b, const Limbs<L>& n,
                       std::uint64_t inverse) noexcept {
  std::uint64_t t[L + 2] = {};
  for (std::size_t i = 0; i < L; ++i) {
    std::uint64_t carry = 0;
    const std::uint64_t bi = b[i];
    for (std::size_t j = 0; j < L; ++j) {
      const u128 v = static_cast<u128>(a[j]) * bi + t[j] + carry;
      t[j] = static_cast<std::uint64_t>(v);
      carry = static_cast<std::uint64_t>(v >> 64);
    }
    u128 top = static_cast<u128>(t[L]) + carry;
    t[L] = static_cast<std::uint64_t>(top);
    t[L + 1] = static_cast<std::uint64_t>(top >> 64);

    const std::uint64_t m = t[0] * inverse;
    u128 v = static_cast<u128>(m) * n[0] + t[0];
    carry = static_cast<std::uint64_t>(v >> 64);
    for (std::size_t j = 1; j < L; ++j) {
      v = static_cast<u128>(m) * n[j] + t[j] + carry;
      t[j - 1] = static_cast<std::uint64_t>(v);
      carry = static_cast<std::uint64_t>(v >> 64);
    }
    top = static_cast<u128>(t[L]) + carry;
    t[L - 1] = static_cast<std::uint64_t>(top);
    t[L] = t[L + 1] + static_cast<std::uint64_t>(top >> 64);
  }
  Limbs<L> out;
  for (std::size_t i = 0; i < L; ++i) out[i] = t[i];
  if (t[L] != 0 || at_least(out, n)) subtract(out, out, n);
  r = out;
}

// 2a mod n, for a below n.
template <std::size_t L>
constexpr void twice_mod(Limbs<L>& r, const Limbs<L>& a, const Limbs<L>& n) noexcept {
  Limbs<L> t{};
  const std::uint64_t carry = twice(t, a);
  if (carry != 0 || at_least(t, n)) subtract(t, t, n);
  r = t;
}

// 2^(128 L) mod n, which brings a number into Montgomery's form: 128 L doublings of 1, for any odd n above 1.
template <std::size_t L>
constexpr void square_of_r(Limbs<L>& r, const Limbs<L>& n) noexcept {
  Limbs<L> t{};
  t[0] = 1;
  for (std::size_t i = 0; i < 128 * L; ++i) twice_mod(t, t, n);
  r = t;
}

// The same for an n with its top bit set, and L a power of two, in 1 + log2(64 L) steps: 2^(64 L) mod n is then
// 2^(64 L) - n; doubled, it is 2 in Montgomery's form; squared log2(64 L) times, 2^(64 L) in that form.
template <std::size_t L>
inline void square_of_r_fast(Limbs<L>& r, const Limbs<L>& n, std::uint64_t inverse) noexcept {
  static_assert(L != 0 && (L & (L - 1)) == 0);
  Limbs<L> t{};
  const Limbs<L> zero{};
  subtract(t, zero, n);
  twice_mod(t, t, n);
  for (std::size_t bits = 64 * L; bits > 1; bits /= 2) montgomery(t, t, t, n, inverse);
  r = t;
}

}  // namespace en::dk::big
