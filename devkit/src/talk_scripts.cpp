#include "en/dk/talk_scripts.hpp"

#include <utility>

#include "en/dk/placement.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kCharacter = 2;   // the placement file's type of somebody who stands there
constexpr std::size_t kMostKept = 8;      // maps whose bodies are kept
constexpr std::uint8_t kOpenWorlds = 60;  // the areas from here on are cut into squares

std::uint32_t number(MapId m) noexcept {
  return std::uint32_t{m.area} << 24 | std::uint32_t{m.column} << 16 | std::uint32_t{m.row} << 8 | m.last;
}

// Every number that a map can have (0013 §12.3): the blocks of the areas below the open worlds, then these's squares, the
// larger ones first, each also as the variant that stands ten higher.
std::vector<MapId> every_map() {
  std::vector<MapId> out;
  out.reserve(32'216);
  for (std::uint8_t area = 10; area < kOpenWorlds; ++area) {
    for (std::uint8_t block = 0; block < 100; ++block) out.push_back({area, block, 0, 0});
  }
  for (const int last : {2, 1, 0}) {
    const int side = 72 >> last;
    for (const int more : {0, 10}) {
      for (const std::uint8_t area : {std::uint8_t{60}, std::uint8_t{61}}) {
        for (int column = 0; column < side; ++column) {
          for (int row = 0; row < side; ++row) {
            out.push_back({area, static_cast<std::uint8_t>(column), static_cast<std::uint8_t>(row),
                           static_cast<std::uint8_t>(last + more)});
          }
        }
      }
    }
  }
  return out;
}

// Every number that a file of talks can have: every map's, then those that no map has. One of these holds the talks that
// many maps share, such as that of the sites of grace, and of somebody who speaks only there (0013 §17.7): the areas
// that no map has, by their blocks, and of the first of them every number.
std::vector<MapId> every_talks_file() {
  std::vector<MapId> out = every_map();
  out.reserve(out.size() + 14'799);
  for (std::uint8_t row = 0; row < 100; ++row) {
    for (std::uint8_t last = 0; last < 100; ++last) out.push_back({0, 0, row, last});
  }
  for (std::uint8_t area = 0; area < 100; ++area) {
    if (area >= 10 && area <= 61) continue;  // the maps' own
    for (std::uint8_t block = area == 0 ? 1 : 0; block < 100; ++block) out.push_back({area, block, 0, 0});
  }
  return out;
}

// The larger squares that hold one of the open worlds'.
std::vector<MapId> over(MapId map) {
  std::vector<MapId> out;
  if (map.area < kOpenWorlds) return out;
  const int own = map.last % 10;
  for (int last = own + 1; last <= 2; ++last) {
    out.push_back({map.area, static_cast<std::uint8_t>(map.column >> (last - own)),
                   static_cast<std::uint8_t>(map.row >> (last - own)), static_cast<std::uint8_t>(last)});
  }
  return out;
}

}  // namespace

void TalkScripts::keep(std::vector<std::byte> bytes, std::size_t file, std::uint32_t talk) {
  one_.reset(), unread_.reset();
  const auto binder = open_binder(bytes);
  if (!binder || file >= binder->files().size()) {  // it was read before, so the game's files have changed
    unread_ = binder ? Fault{FaultKind::NotFound, 0, 0, 0} : binder.error();
    return;
  }
  auto script = Talk::open(binder->files()[file].bytes);
  if (!script) {
    unread_ = script.error();
    return;
  }
  one_.emplace(One{talk, std::move(bytes), std::move(*script)});
}

std::optional<Binder> TalkScripts::open(const GameFiles& files, MapId map, std::vector<std::byte>& bytes) {
  auto read = files.read(talks_path(map));
  if (!read && read.error().kind == FaultKind::NotFound) return std::nullopt;
  if (read) bytes = std::move(*read);
  auto binder = read ? open_binder(bytes) : proto::Expected<Binder, Fault>(proto::Unexpected{read.error()});
  if (binder) return std::move(*binder);
  if (!refused_) refused_ = binder.error();
  ++unread_binders_;
  return std::nullopt;
}

bool TalkScripts::look(const GameFiles& files, MapId map, std::uint32_t talk) {
  std::vector<std::byte> bytes;
  const auto binder = open(files, map, bytes);
  if (!binder) return false;
  std::optional<std::size_t> its;
  for (std::size_t i = 0; i < binder->files().size(); ++i) {
    const auto n = talk_number(binder->name(binder->files()[i]));
    if (!n) continue;
    places_.try_emplace(*n, Place{map, i});
    if (*n == talk && !its) its = i;
  }
  if (!its) return false;
  keep(std::move(bytes), *its, talk);
  return true;
}

bool TalkScripts::look_near(const GameFiles& files, MapId map, std::uint32_t talk) {
  std::vector<MapId> maps{map, {map.area, 0, 0, 0}};
  for (const MapId m : over(map)) maps.push_back(m);
  if (map.area < kOpenWorlds) {
    for (std::uint8_t block = 1; block < 100; ++block) maps.push_back({map.area, block, 0, 0});
  }
  for (const MapId m : maps) {
    if (looked_.insert(number(m)).second && look(files, m, talk)) return true;
  }
  return false;
}

proto::Expected<const Talk*, Fault> TalkScripts::script(const GameFiles& files, std::uint32_t talk,
                                                        std::optional<MapId> near) {
  const auto found = [&]() -> proto::Expected<const Talk*, Fault> {
    if (!one_ || one_->talk != talk) return proto::Unexpected{unread_.value_or(Fault{FaultKind::NotFound, 0, 0, 0})};
    return &one_->script;
  };
  if (one_ && one_->talk == talk) return found();
  one_.reset(), unread_.reset();
  if (const auto at = places_.find(talk); at != places_.end()) {
    auto bytes = files.read(talks_path(at->second.map));
    if (!bytes) return proto::Unexpected{bytes.error()};
    keep(std::move(*bytes), at->second.file, talk);
    return found();
  }
  if (near && look_near(files, *near, talk)) return found();
  if (maps_.empty()) maps_ = every_talks_file();
  while (next_ < maps_.size()) {
    const MapId map = maps_[next_++];
    if (!looked_.contains(number(map)) && look(files, map, talk)) return found();
  }
  return proto::Unexpected{refused_.value_or(Fault{FaultKind::NotFound, 0, 0, 0})};
}

std::uint32_t TalkScripts::each(const GameFiles& files, const std::function<void(std::uint32_t, const Talk&)>& take) {
  if (maps_.empty()) maps_ = every_talks_file();
  std::set<std::uint32_t> seen;
  std::uint32_t unread = 0;
  const std::uint32_t before = unread_binders_;
  for (const MapId map : maps_) {
    std::vector<std::byte> bytes;
    const auto binder = open(files, map, bytes);
    for (std::size_t i = 0; binder && i < binder->files().size(); ++i) {
      const auto n = talk_number(binder->name(binder->files()[i]));
      if (!n) continue;
      places_.try_emplace(*n, Place{map, i});
      if (!seen.insert(*n).second) continue;
      if (const auto talk = Talk::open(binder->files()[i].bytes)) take(*n, *talk);
      else ++unread;
    }
  }
  next_ = maps_.size();
  return unread + (unread_binders_ - before);
}

proto::Expected<const std::vector<Standing::Body>*, Fault> Standing::bodies(const GameFiles& files, MapId map) {
  if (const auto at = maps_.find(number(map)); at != maps_.end()) return &at->second;
  std::vector<Body> out;
  const auto bytes = files.read(placement_path(map));
  if (!bytes && bytes.error().kind != FaultKind::NotFound) return proto::Unexpected{bytes.error()};
  if (bytes) {
    const auto placement = read_placement(*bytes);
    if (!placement) return proto::Unexpected{placement.error()};
    for (const Placement::Part& p : placement->parts) {
      if (p.type == kCharacter && p.character) out.push_back({p.entity, p.character->row, p.character->talk});
    }
  }
  if (maps_.size() == kMostKept) maps_.clear();
  return &maps_.emplace(number(map), std::move(out)).first->second;
}

proto::Expected<std::optional<std::uint32_t>, Fault> Standing::talk_of(const GameFiles& files, MapId map,
                                                                       std::uint32_t entity, std::uint32_t row) {
  std::vector<MapId> maps{map};
  if (entity != 0) {
    for (const MapId m : over(map)) maps.push_back(m);
  }
  for (const MapId m : maps) {
    const auto there = bodies(files, m);
    if (!there) return proto::Unexpected{there.error()};
    const Body* its = nullptr;
    for (const Body& b : **there) {
      if (entity != 0 ? b.entity != entity : b.row != static_cast<std::int64_t>(row)) continue;
      if (its != nullptr) return std::optional<std::uint32_t>();
      its = &b;
    }
    if (its == nullptr) continue;
    if (row != 0 && its->row != static_cast<std::int64_t>(row)) return std::optional<std::uint32_t>();
    return std::optional<std::uint32_t>(its->talk > 0 ? static_cast<std::uint32_t>(its->talk) : 0);
  }
  return std::optional<std::uint32_t>();
}

TalkingBodies talking_bodies(const GameFiles& files) {
  TalkingBodies out;
  std::set<TalkingBody> all;
  for (const MapId map : every_map()) {
    const auto bytes = files.read(placement_path(map));
    if (!bytes && bytes.error().kind == FaultKind::NotFound) continue;
    const auto placement = bytes ? read_placement(*bytes) : proto::Expected<Placement, Fault>(proto::Unexpected{bytes.error()});
    if (!placement) {
      ++out.unread;
      continue;
    }
    ++out.maps;
    for (const Placement::Part& p : placement->parts) {
      if (p.type != kCharacter || !p.character || p.character->talk <= 0) continue;
      all.insert({static_cast<std::uint32_t>(p.character->talk), p.character->row});
    }
  }
  out.bodies.assign(all.begin(), all.end());
  return out;
}

}  // namespace en::dk
