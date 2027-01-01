#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <optional>
#include <string_view>

#include "en/dk/turnings.hpp"
#include "little.hpp"
#include "movement_binders.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::f32;
using little::fits;
using little::u32;

// The file is a box of boxes (public knowledge of the format, a lead): each begins with its size, its own eight bytes
// counted in, from the highest byte down and with two marks in the uppermost bits, and with four letters. Two are read:
//   DATA         everything the file holds, where a pointer is the number of an item
//   INDX > ITEM  twelve bytes an item: its kind, where it stands in DATA, how many of them
struct Boxes {
  std::optional<Bytes> data, items;
};

constexpr std::uint32_t kSize = 0x3fff'ffff;

std::uint32_t box_size(Bytes b, std::uint64_t at) noexcept {
  const std::uint32_t v = u32(b, at);
  return ((v << 24) | ((v & 0xff00) << 8) | ((v >> 8) & 0xff00) | (v >> 24)) & kSize;
}

// Hands each box inside `in` to `take`. False when they don't fill it as they should.
template <class Take>
bool boxes(Bytes in, const Take& take) noexcept {
  for (std::uint64_t at = 0; at < in.size();) {
    if (!fits(in, at, 8)) return false;
    const std::uint32_t size = box_size(in, at);
    if (size < 8 || !fits(in, at, size)) return false;
    take(in.subspan(static_cast<std::size_t>(at) + 4), in.subspan(static_cast<std::size_t>(at) + 8, size - 8));
    at += size;
  }
  return true;
}

std::optional<Boxes> boxes_of(Bytes file) noexcept {
  if (!fits(file, 0, 8) || !little::begins(file.subspan(4), "TAG0")) return std::nullopt;
  const std::uint32_t whole = box_size(file, 0);
  if (whole < 8 || whole > file.size()) return std::nullopt;
  Boxes out;
  bool twice = false, inside = true;
  const auto keep = [&](std::optional<Bytes>& to, Bytes what) { twice = twice || to.has_value(), to = what; };
  const bool right = boxes(file.subspan(8, whole - 8), [&](Bytes name, Bytes what) {
    if (little::begins(name, "DATA")) keep(out.data, what);
    if (!little::begins(name, "INDX")) return;
    inside = boxes(what, [&](Bytes inner, Bytes items) {
      if (little::begins(inner, "ITEM")) keep(out.items, items);
    }) && inside;
  });
  if (!right || !inside || twice || !out.data || !out.items) return std::nullopt;
  return out;
}

// One of the three axes, either way; -1 for anything else. The fourth number says nothing.
int axis(Bytes b, std::uint64_t at) noexcept {
  int which = -1;
  for (int i = 0; i < 3; ++i) {
    const float v = std::abs(f32(b, at + static_cast<std::uint64_t>(i) * 4));
    if (v <= 1e-4f) continue;
    if (!(std::abs(v - 1.0f) <= 1e-4f) || which >= 0) return -1;
    which = i;
  }
  return which;
}

struct Path {
  double turned = 0, moved = 0, seconds = 0;
};

// The list of moments: sixteen bytes each, where the body stands (three numbers) and how far it is turned.
std::optional<Path> path_of(Bytes data, std::uint64_t at, std::uint32_t moments) noexcept {
  if (!fits(data, at, moments, 16)) return std::nullopt;
  Path out;
  double before = 0, from[3] = {}, to[3] = {};
  for (std::uint32_t m = 0; m < moments; ++m) {
    const std::uint64_t here = at + std::uint64_t{m} * 16;
    for (std::size_t i = 0; i < 3; ++i) {
      to[i] = f32(data, here + i * 4);
      if (!(std::abs(to[i]) <= 1e5)) return std::nullopt;
      if (m == 0) from[i] = to[i];
    }
    const double turned = f32(data, here + 12);
    if (!(std::abs(turned) <= 1e3)) return std::nullopt;
    // From one moment to the next it is never more than half round, so a jump from one side to the other is none.
    if (m > 0) out.turned += std::remainder(turned - before, 2 * std::numbers::pi);
    before = turned;
  }
  out.turned *= 180 / std::numbers::pi;
  out.moved = std::hypot(to[0] - from[0], to[1] - from[1], to[2] - from[2]);
  return out;
}

}  // namespace

// The way stands in DATA, sixteen bytes to a step, and is known by its look (a lead as well): which axis is upright and
// which is ahead, both with four numbers; how many seconds it lasts; and eight bytes further the item with its moments.
MovementWay read_movement_way(Bytes file) noexcept {
  using Says = MovementWay::Says;
  MovementWay out;
  const auto in = boxes_of(file);
  if (!in) {
    out.says = Says::Other;
    return out;
  }
  const Bytes data = *in->data, items = *in->items;
  std::optional<Path> way;
  bool unclear = false;
  for (std::uint64_t at = 0; fits(data, at, 56); at += 16) {
    const int up = axis(data, at);
    const int ahead = up < 0 ? -1 : axis(data, at + 16);
    const float seconds = f32(data, at + 32);
    if (ahead < 0 || ahead == up || !(seconds > 0.0f && seconds < 1e4f)) continue;
    const std::uint32_t item = u32(data, at + 40);
    if (item == 0) continue;  // a list with nothing in it
    if (!fits(items, std::uint64_t{item} * 12, 12)) {
      unclear = true;
      continue;
    }
    auto path = path_of(data, u32(items, std::uint64_t{item} * 12 + 4), u32(items, std::uint64_t{item} * 12 + 8));
    if (!path) {
      unclear = true;
      continue;
    }
    path->seconds = seconds;
    unclear = unclear || (way && (way->turned != path->turned || way->moved != path->moved));
    way = path;
  }
  out.says = unclear ? Says::Unclear : way ? Says::Read : Says::Still;
  if (out.says != Says::Read) return out;
  out.turned = way->turned, out.moved = way->moved;
  out.lasts = static_cast<std::uint32_t>(std::max(1.0, std::round(way->seconds * 1000)));
  const auto curves = packed_numbers(file);
  out.agrees = curves && std::max(curves->lasts, out.lasts) - std::min(curves->lasts, out.lasts) <= 2;
  return out;
}

}  // namespace en::dk
