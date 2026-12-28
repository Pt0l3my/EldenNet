#pragma once
// The form of the game's strings, for the readers of its text tables (readers.cpp, talk_words.cpp).
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "en/proto/fixed.hpp"

namespace en::gal {

// UTF-16 to sanitised UTF-8 (R13's spirit): printable characters only, surrogate pairs joined, a lone surrogate dropped.
// False where not all of it fits: `out` has what does.
template <std::size_t N>
bool to_utf8(std::span<const char16_t> units, proto::FixedString<N>& out) {
  std::array<char, N> buf{};
  std::size_t n = 0;
  bool whole = true;
  const auto put = [&](std::uint32_t cp) {
    std::array<char, 4> b{};
    std::size_t len = 0;
    if (cp < 0x80) {
      b[len++] = static_cast<char>(cp);
    } else if (cp < 0x800) {
      b[len++] = static_cast<char>(0xC0 | (cp >> 6));
      b[len++] = static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
      b[len++] = static_cast<char>(0xE0 | (cp >> 12));
      b[len++] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      b[len++] = static_cast<char>(0x80 | (cp & 0x3F));
    } else {
      b[len++] = static_cast<char>(0xF0 | (cp >> 18));
      b[len++] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
      b[len++] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      b[len++] = static_cast<char>(0x80 | (cp & 0x3F));
    }
    if (n + len > buf.size()) return false;
    for (std::size_t i = 0; i < len; ++i) buf[n++] = b[i];
    return true;
  };
  for (std::size_t i = 0; i < units.size(); ++i) {
    std::uint32_t cp = units[i];
    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < units.size() && units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF) {
      cp = 0x10000 + ((cp - 0xD800) << 10) + (units[i + 1] - 0xDC00);
      ++i;
    } else if (cp >= 0xD800 && cp <= 0xDFFF) {
      continue;
    }
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0) || cp == 0xFFFE || cp == 0xFFFF) continue;
    if (!put(cp)) {
      whole = false;
      break;
    }
  }
  (void)out.assign_prefix(std::string_view(buf.data(), n));
  return whole;
}

// The units of a string as they were copied.
inline std::span<const char16_t> text_of(std::span<const std::byte> bytes, std::span<char16_t> room) {
  const std::size_t n = std::min(bytes.size() / 2, room.size());
  for (std::size_t u = 0; u < n; ++u) {
    room[u] = static_cast<char16_t>(std::to_integer<unsigned>(bytes[2 * u]) |
                                    (std::to_integer<unsigned>(bytes[2 * u + 1]) << 8));
  }
  return room.first(n);
}

// A line as it is said: a break is a space, what stands in the game's own marks (<?…?>) is left out, and no space is
// doubled or stands at an end. In place; the units that are left.
inline std::size_t said(std::span<char16_t> units) {
  std::size_t n = 0;
  for (std::size_t i = 0; i < units.size(); ++i) {
    char16_t c = units[i];
    if (c == u'<' && i + 1 < units.size() && units[i + 1] == u'?') {
      std::size_t end = i + 2;
      while (end + 1 < units.size() && !(units[end] == u'?' && units[end + 1] == u'>')) ++end;
      if (end + 1 < units.size()) {
        i = end + 1;
        continue;
      }
    }
    if (c < 0x20 || c == 0x3000) c = u' ';
    if (c == u' ' && (n == 0 || units[n - 1] == u' ')) continue;
    units[n++] = c;
  }
  while (n != 0 && units[n - 1] == u' ') --n;
  return n;
}

}  // namespace en::gal
