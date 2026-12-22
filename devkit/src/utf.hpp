#pragma once
// The game's 16-bit text as UTF-8. Half of a pair on its own becomes U+FFFD.
#include <cstddef>
#include <cstdint>
#include <string>

namespace en::dk {

inline constexpr std::uint32_t kNoText = 0xfffd;

inline void append_utf8(std::string& out, std::uint32_t c) {
  const auto put = [&](std::uint32_t v) { out.push_back(static_cast<char>(v)); };
  if (c < 0x80) {
    put(c);
  } else if (c < 0x800) {
    put(0xc0 | (c >> 6));
    put(0x80 | (c & 0x3f));
  } else if (c < 0x10000) {
    put(0xe0 | (c >> 12));
    put(0x80 | ((c >> 6) & 0x3f));
    put(0x80 | (c & 0x3f));
  } else {
    put(0xf0 | (c >> 18));
    put(0x80 | ((c >> 12) & 0x3f));
    put(0x80 | ((c >> 6) & 0x3f));
    put(0x80 | (c & 0x3f));
  }
}

// `letter(i)` gives the i-th 16-bit letter; a zero ends the text, and so does `most`.
template <class Letter>
[[nodiscard]] std::string utf8_of(std::size_t most, Letter&& letter) {
  std::string out;
  for (std::size_t i = 0; i < most; ++i) {
    std::uint32_t c = letter(i);
    if (c == 0) break;
    if (c >= 0xd800 && c < 0xe000) {  // half of a pair: both halves make one letter
      const std::uint32_t low = c < 0xdc00 && i + 1 < most ? letter(i + 1) : 0;
      if (low >= 0xdc00 && low < 0xe000) {
        c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
        ++i;
      } else {
        c = kNoText;
      }
    }
    append_utf8(out, c);
  }
  return out;
}

}  // namespace en::dk
