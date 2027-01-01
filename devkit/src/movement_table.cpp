#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "en/dk/movements.hpp"
#include "little.hpp"
#include "movement_binders.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::f32;
using little::fits;
using little::u32;
using little::u64;
using little::u8;

constexpr std::uint32_t kSet = 1'000'000;

// What an entry says of itself: whose movement it has. Places are from the start of the file.
//   entry   where its events, their groups and their times stand, and where this stands (four places of 8 bytes)
//   this    its kind (8 bytes), the place right behind this pair, where its name stands; then, by the kind:
//           0  whether it goes round, whether it takes another's movement, two more bytes, the other's number
//           1  the number of the one it is
MovementTable::Of entry_of(Bytes file, std::uint32_t number, std::uint64_t at) {
  MovementTable::Of out{number, Movement::Entry::Unclear, 0};
  if (!fits(file, at, 48)) return out;
  const std::uint64_t own = u64(file, at + 24);
  if (!fits(file, own, 32) || u64(file, own + 8) != own + 16) return out;
  const std::uint64_t kind = u64(file, own);
  if (kind == 1) {
    out.entry = Movement::Entry::Another, out.other = u32(file, own + 24);
  } else if (kind == 0 && u8(file, own + 25) <= 1) {
    const bool takes = u8(file, own + 25) == 1;
    out.entry = takes ? Movement::Entry::Takes : Movement::Entry::Own;
    if (takes) out.other = u32(file, own + 28);
  }
  return out;
}

bool near(float a, float b, float of) { return std::abs(a - b) <= of * 0.01f; }

}  // namespace

bool looks_like_movement_table(Bytes file) noexcept { return little::begins(file, "TAE "); }

// The table (little-endian, with places of 8 bytes; a lead):
//   0    "TAE ", three zeros, 0xff for the long places; the version; the file's size
//   32   where the table's own numbers stand: its number, how many entries, where they stand (8 bytes)
//   there, for each entry in the order of its numbers: its number (8 bytes), and where it stands (8 bytes)
proto::Expected<MovementTable, Fault> read_movement_table(Bytes file, std::uint32_t set,
                                                          std::span<const std::uint32_t> wanted) {
  if (!looks_like_movement_table(file) || !fits(file, 0, 40)) return proto::Unexpected(Fault{FaultKind::Malformed});
  if (u32(file, 4) != 0xff000000u) return proto::Unexpected(Fault{FaultKind::Unsupported, 4, u32(file, 4)});
  MovementTable out;
  out.version = u32(file, 8);
  const std::uint64_t own = u64(file, 32);
  if (!fits(file, own, 16)) return proto::Unexpected(Fault{FaultKind::Malformed, 32, own, file.size()});
  out.entries = u32(file, own + 4);
  const std::uint64_t list = u64(file, own + 8);
  if (!fits(file, list, out.entries, 16)) return proto::Unexpected(Fault{FaultKind::Malformed, own + 8, list, file.size()});
  std::uint64_t before = 0;
  for (std::uint32_t i = 0; i < out.entries; ++i) {
    const std::uint64_t number = u64(file, list + std::uint64_t{i} * 16);
    if ((i > 0 && number <= before) || number >= std::uint64_t{1000} * kSet) {
      return proto::Unexpected(Fault{FaultKind::Malformed, list + std::uint64_t{i} * 16, number, before});
    }
    before = number;
    const auto whole = static_cast<std::uint32_t>(number < kSet ? number + std::uint64_t{set} * kSet : number);
    if (std::find(wanted.begin(), wanted.end(), whole) == wanted.end()) continue;
    out.found.push_back(entry_of(file, whole, u64(file, list + std::uint64_t{i} * 16 + 8)));
  }
  return out;
}

// A movement packed by curves says in seven numbers of 4 bytes, one behind the other: how many pictures it has, in how many
// blocks, how many a block holds at most, one number more, how many seconds a block lasts, one divided by that, and how
// many seconds a picture stands. The last four bear one another out, so the place needn't be known. A lead as well.
std::optional<PackedNumbers> packed_numbers(Bytes file) noexcept {
  std::optional<PackedNumbers> out;
  for (std::uint64_t at = 0; fits(file, at, 28); at += 4) {
    const std::uint32_t pictures = u32(file, at), blocks = u32(file, at + 4), most = u32(file, at + 8);
    if (pictures == 0 || pictures > 1'000'000 || most < 2 || most > 65'536 || blocks == 0 || blocks > pictures) continue;
    if (std::uint64_t{blocks} * most < pictures || std::uint64_t{blocks - 1} * (most - 1) >= pictures) continue;
    const float block = f32(file, at + 16), by = f32(file, at + 20), stands = f32(file, at + 24);
    if (!(stands >= 0.001f && stands <= 1.0f) || !(block > 0.0f && block < 1e5f) || !(by > 0.0f && by < 1e4f)) continue;
    if (!near(block, static_cast<float>(most - 1) * stands, block) || !near(block * by, 1.0f, 1.0f)) continue;
    const double lasts = static_cast<double>(pictures - 1) * static_cast<double>(stands) * 1000.0;
    const auto whole = static_cast<std::uint32_t>(std::clamp(std::round(lasts), 1.0, 4e9));
    if (out && out->lasts != whole) return std::nullopt;  // two that say different things: it isn't known which
    if (!out) out = PackedNumbers{at, whole};
  }
  return out;
}

std::optional<std::uint32_t> movement_length(Bytes file) noexcept {
  const auto numbers = packed_numbers(file);
  return numbers ? std::optional(numbers->lasts) : std::nullopt;
}

}  // namespace en::dk
