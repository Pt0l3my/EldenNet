#include "en/dk/map_tiles.hpp"

#include <algorithm>
#include <utility>

namespace en::dk {

proto::Expected<MapTiles, Fault> MapTiles::open(const GameFiles& files) {
  auto first = files.read(kTilesPath);
  if (!first) return proto::Unexpected{first.error()};
  auto second = files.find(kTileBytesPath);
  if (!second) return proto::Unexpected{second.error()};
  MapTiles out(std::move(*first), std::move(*second));
  auto list = open_split_binder(out.first_, out.second_.stored());
  if (!list) return proto::Unexpected{list.error()};
  out.list_ = std::move(*list);
  const auto all = out.list_.files();
  for (std::uint32_t i = 0; i < all.size(); ++i) {
    if (const auto name = tile_name(out.list_.name(all[i]))) out.places_.push_back({tile_key(*name), i});
  }
  std::sort(out.places_.begin(), out.places_.end(), [](const Place& a, const Place& b) {
    return a.key != b.key ? a.key < b.key : a.number < b.number;
  });
  return out;
}

std::optional<std::uint32_t> MapTiles::find(const TileName& tile) const noexcept {
  const auto at = std::lower_bound(places_.begin(), places_.end(), tile_key(tile),
                                   [](const Place& p, std::uint64_t key) { return p.key < key; });
  if (at == places_.end() || at->key != tile_key(tile)) return std::nullopt;
  return at->number;
}

proto::Expected<std::vector<std::byte>, Fault> MapTiles::bytes(const GameFiles& files, std::uint32_t number) const {
  if (number >= list_.files().size()) {
    return proto::Unexpected{Fault{FaultKind::NotFound, 0, number, list_.files().size()}};
  }
  const Binder::File& f = list_.files()[number];
  return files.read_inner(second_, f.at, f.stored);
}

proto::Expected<TilePicture, Fault> MapTiles::read(const GameFiles& files, const TileName& tile) const {
  const auto number = find(tile);
  if (!number) return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, places_.size()}};
  auto file = bytes(files, *number);
  if (!file) return proto::Unexpected{file.error()};
  const auto pack = open_textures(*file);
  if (!pack) return proto::Unexpected{pack.error()};
  if (pack->empty()) return proto::Unexpected{Fault{FaultKind::Malformed, 8, 0, 1}};
  const auto image = read_dds(pack->front().file);
  if (!image) return proto::Unexpected{image.error()};
  return TilePicture{std::move(*file), *image};
}

}  // namespace en::dk
