#pragma once
// Tables of movements, movements' files and ways of a whole body made up here, laid out as the reader takes them to be.
#include <algorithm>
#include <bit>
#include <cstdint>
#include <initializer_list>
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

// One moment of a body's way: where it stands, and how far it is turned (in half rounds, so 1 looks back).
struct Moment {
  float x = 0, y = 0, z = 0, turned = 0;
};

inline void set_float(Bytes& b, std::size_t at, float v) { set(b, at, std::bit_cast<std::uint32_t>(v), 4); }

// A box in a movement's file: its size from the highest byte down, its four letters, what is in it.
inline Bytes box(const std::string& name, const Bytes& in, std::uint8_t marks = 0) {
  Bytes out(8 + in.size());
  for (std::size_t i = 0; i < 4; ++i) {
    out[i] = static_cast<std::byte>(out.size() >> (24 - 8 * i)), out[4 + i] = static_cast<std::byte>(name[i]);
  }
  out[0] |= static_cast<std::byte>(marks << 6);
  std::copy(in.begin(), in.end(), out.begin() + 8);
  return out;
}

// What a movement's file holds: a way of the whole body that lasts so many seconds, and beside it the numbers of the
// curves. `kWay` and `kItem` are where the way and the number of its item stand in it, for a case that spoils them.
inline constexpr std::size_t kWay = 0x40, kItem = kWay + 40, kMoments = 0xc0;
struct WaySpec {
  std::vector<Moment> moments;
  float seconds = 1.0f;
  std::uint32_t pictures = 31;  // of the curves, thirty a second; 0 for none
  std::uint32_t item = 2;
};
inline Bytes way_data(const WaySpec& w) {
  Bytes out(kMoments + w.moments.size() * 16);
  set_float(out, kWay + 4, 1.0f), set_float(out, kWay + 16 + 8, 1.0f);
  set_float(out, kWay + 32, w.seconds), set(out, kItem, w.item, 8);
  for (std::size_t i = 0; i < w.moments.size(); ++i) {
    const Moment& m = w.moments[i];
    const std::size_t at = kMoments + i * 16;
    set_float(out, at, m.x), set_float(out, at + 4, m.y), set_float(out, at + 8, m.z);
    set_float(out, at + 12, m.turned * 3.14159265f);
  }
  if (w.pictures > 0) {
    const Bytes curves = movement(w.pictures, 4);
    out.insert(out.end(), curves.begin(), curves.end());
  }
  return out;
}
inline Bytes way_items(const WaySpec& w) {
  Bytes out(36);  // the first item is none, the second the way itself
  set(out, 12, 0x10000007, 4), set(out, 16, kWay, 4), set(out, 20, 1, 4);
  set(out, 24, 0x20000009, 4), set(out, 28, kMoments, 4), set(out, 32, w.moments.size(), 4);
  return out;
}
inline Bytes joined(std::initializer_list<Bytes> parts) {
  Bytes out;
  for (const Bytes& p : parts) out.insert(out.end(), p.begin(), p.end());
  return out;
}
inline Bytes way_file(const Bytes& data, const Bytes& items) {
  return box("TAG0", joined({box("SDKV", Bytes(8), 1), box("DATA", data, 1), box("TYPE", box("TPTR", Bytes(16), 1)),
                             box("INDX", joined({box("ITEM", items, 1), box("PTCH", Bytes(12), 1)}))}));
}
inline Bytes way_file(const WaySpec& w) { return way_file(way_data(w), way_items(w)); }

}  // namespace invented
