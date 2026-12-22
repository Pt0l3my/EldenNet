#pragma once
// Numbers and names out of a little-endian file. `fits` is asked first; the reads after it take the bytes as given.
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "utf.hpp"

namespace en::dk::little {

using Bytes = std::span<const std::byte>;

// Whether `count` records of `each` bytes lie inside from `at` on, with nothing that can overflow.
[[nodiscard]] constexpr bool fits(Bytes b, std::uint64_t at, std::uint64_t count, std::uint64_t each = 1) noexcept {
  return at <= b.size() && (each == 0 || count <= (b.size() - at) / each);
}

template <class T>
[[nodiscard]] constexpr T number(Bytes b, std::uint64_t at) noexcept {
  T v = 0;
  for (std::size_t i = sizeof(T); i > 0; --i) {
    const auto next = std::to_integer<std::uint64_t>(b[static_cast<std::size_t>(at) + i - 1]);
    v = static_cast<T>((std::uint64_t{v} << 8) | next);
  }
  return v;
}
[[nodiscard]] constexpr std::uint8_t u8(Bytes b, std::uint64_t at) noexcept { return number<std::uint8_t>(b, at); }
[[nodiscard]] constexpr std::uint16_t u16(Bytes b, std::uint64_t at) noexcept { return number<std::uint16_t>(b, at); }
[[nodiscard]] constexpr std::uint32_t u32(Bytes b, std::uint64_t at) noexcept { return number<std::uint32_t>(b, at); }
[[nodiscard]] constexpr std::uint64_t u64(Bytes b, std::uint64_t at) noexcept { return number<std::uint64_t>(b, at); }
[[nodiscard]] constexpr float f32(Bytes b, std::uint64_t at) noexcept { return std::bit_cast<float>(u32(b, at)); }

[[nodiscard]] constexpr bool begins(Bytes b, std::string_view magic) noexcept {
  return b.size() >= magic.size() && std::equal(magic.begin(), magic.end(), b.begin(), [](char c, std::byte x) {
           return static_cast<std::byte>(static_cast<unsigned char>(c)) == x;
         });
}

// The 16-bit text at `at`, as UTF-8, up to its zero, `most` letters or the end of the file, whichever comes first.
[[nodiscard]] inline std::string wide_text(Bytes b, std::uint64_t at, std::size_t most) {
  if (at >= b.size()) return {};
  const Bytes from = b.subspan(static_cast<std::size_t>(at));
  return utf8_of(std::min(most, from.size() / 2), [&](std::size_t i) { return std::uint32_t{u16(from, i * 2)}; });
}

}  // namespace en::dk::little
