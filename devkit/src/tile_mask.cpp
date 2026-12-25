#include "en/dk/tile_mask.hpp"

#include <algorithm>
#include <string_view>

namespace en::dk {
namespace {

// The file, walked once from its start.
struct Walk {
  std::string_view all;
  std::size_t at = 0;

  void blank() noexcept {
    while (at < all.size() && (all[at] == ' ' || all[at] == '\t' || all[at] == '\r' || all[at] == '\n')) ++at;
  }
  bool take(std::string_view word) noexcept {
    if (!all.substr(at).starts_with(word)) return false;
    at += word.size();
    return true;
  }
  // name="digits", with a blank before it.
  bool attribute(std::string_view name, std::uint64_t most, std::uint64_t& value) noexcept {
    const std::size_t before = at;
    blank();
    if (at == before || !take(name) || !take("=\"")) return false;
    value = 0;
    const std::size_t digits = at;
    for (; at < all.size() && all[at] >= '0' && all[at] <= '9'; ++at) {
      value = value * 10 + static_cast<std::uint64_t>(all[at] - '0');
      if (value > most) return false;
    }
    return at > digits && take("\"");
  }
};

}  // namespace

proto::Expected<TileMasks, Fault> read_tile_masks(std::span<const std::byte> file, const TileMaskLimits& limits) {
  if (file.size() > limits.max_bytes) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0, file.size(), limits.max_bytes}};
  }
  // SAFETY: the file's bytes seen as characters, their own length.
  Walk w{{reinterpret_cast<const char*>(file.data()), file.size()}};
  const auto refuse = [&](FaultKind kind) { return proto::Unexpected{Fault{kind, w.at, 0, file.size()}}; };
  (void)w.take("\xef\xbb\xbf");
  w.blank();
  if (w.take("<?xml ")) {
    const std::size_t end = w.all.find("?>", w.at);
    if (end == std::string_view::npos) return refuse(FaultKind::Malformed);
    w.at = end + 2;
    w.blank();
  }
  TileMasks out;
  std::uint64_t id = 0;
  if (!w.take("<MapTileMaskList") || !w.attribute("id", 999'999, id)) return refuse(FaultKind::Malformed);
  out.number = static_cast<std::uint32_t>(id);
  w.blank();
  if (!w.take(">")) return refuse(FaultKind::Unsupported);
  for (w.blank(); !w.take("</MapTileMaskList>"); w.blank()) {
    std::uint64_t exists = 0, tile = 0, pieces = 0;
    if (w.at == w.all.size()) return refuse(FaultKind::Malformed);  // it ends before the list does
    if (!w.take("<MapTileMask") || !w.attribute("exists", 1, exists) || !w.attribute("id", 999'999, tile) ||
        !w.attribute("mask", 0xffff'ffff, pieces)) {
      return refuse(FaultKind::Unsupported);
    }
    w.blank();
    if (!w.take("/>")) return refuse(FaultKind::Unsupported);
    if (out.tiles.size() == limits.max_tiles) {
      return proto::Unexpected{Fault{FaultKind::TooLarge, w.at, out.tiles.size() + 1, limits.max_tiles}};
    }
    out.tiles.push_back({static_cast<std::uint8_t>(tile / 10'000), static_cast<std::uint8_t>(tile / 100 % 100),
                         static_cast<std::uint8_t>(tile % 100), exists == 1, static_cast<std::uint32_t>(pieces)});
  }
  w.blank();
  if (w.at != w.all.size() && w.all.find_first_not_of('\0', w.at) != std::string_view::npos) {
    return refuse(FaultKind::Unsupported);  // something stands behind the list
  }
  return out;
}

}  // namespace en::dk
