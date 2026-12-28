#pragma once
// Tables of movements and movements' files made up here, laid out as the reader takes them to be.
#include <bit>
#include <cstdint>
#include <string>
#include <vector>

#include "invented.hpp"
#include "invented_map.hpp"

namespace invented {

struct TableEntry {
  std::uint64_t number = 0;
  std::uint32_t kind = 0;   // 0 stands for itself or takes another's, 1 is another
  bool takes = false;
  std::uint32_t other = 0;
};

inline Bytes movement_table(const std::vector<TableEntry>& entries, std::uint32_t own = 77) {
  constexpr std::size_t kList = 0xc0;
  const std::size_t each = 48 + 48, first = kList + entries.size() * 16;
  Bytes out(first + entries.size() * each);
  const std::string magic = "TAE ";
  for (std::size_t i = 0; i < 4; ++i) out[i] = static_cast<std::byte>(magic[i]);
  out[7] = std::byte{0xff};
  set(out, 8, 0x1000d, 4), set(out, 12, out.size(), 4), set(out, 32, 0x50, 8);
  set(out, 0x50, own, 4), set(out, 0x54, entries.size(), 4), set(out, 0x58, kList, 8);
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const TableEntry& e = entries[i];
    const std::size_t at = first + i * each, says = at + 48;
    set(out, kList + i * 16, e.number, 8), set(out, kList + i * 16 + 8, at, 8);
    set(out, at + 24, says, 8);
    set(out, says, e.kind, 8), set(out, says + 8, says + 16, 8), set(out, says + 16, 4, 8);
    if (e.kind == 0) {
      out[says + 25] = std::byte{e.takes ? std::uint8_t{1} : std::uint8_t{0}};
      set(out, says + 28, e.other, 4);
    } else {
      set(out, says + 24, e.other, 4);
    }
  }
  return out;
}

// A movement of so many pictures, thirty a second, with `before` bytes ahead of the numbers that say so.
inline Bytes movement(std::uint32_t pictures, std::size_t before = 64, std::uint32_t most = 256) {
  Bytes out(before + 28 + 40);
  const float stands = 1.0f / 30.0f, block = static_cast<float>(most - 1) * stands;
  set(out, before, pictures, 4), set(out, before + 4, pictures == 1 ? 1 : (pictures + most - 3) / (most - 1), 4);
  set(out, before + 8, most, 4), set(out, before + 12, 99, 4);
  set(out, before + 16, std::bit_cast<std::uint32_t>(block), 4);
  set(out, before + 20, std::bit_cast<std::uint32_t>(1.0f / block), 4);
  set(out, before + 24, std::bit_cast<std::uint32_t>(stands), 4);
  return out;
}

}  // namespace invented
