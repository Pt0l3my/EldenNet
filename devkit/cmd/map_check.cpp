#include "map_check.hpp"

#include <algorithm>
#include <bit>
#include <bitset>
#include <cmath>
#include <cstdlib>
#include <numeric>
#include <random>

#include "en/dk/bnd4.hpp"
#include "en/dk/model.hpp"
#include "en/dk/pixels.hpp"
#include "en/dk/placement.hpp"
#include "en/dk/tile_mask.hpp"

namespace en::dk::cmd {
namespace {

using Clock = std::chrono::steady_clock;

constexpr float kTile = 256;          // metres of a small tile's side
constexpr std::uint32_t kPiece = 0;   // the placement file's type of a map's own piece

struct Loaded {
  std::optional<PieceNumber> number;
  Model model;
};

// The model in a piece's binder.
proto::Expected<Model, Fault> model_in(std::span<const std::byte> binder) {
  const auto opened = open_binder(binder);
  if (!opened) return proto::Unexpected{opened.error()};
  for (const Binder::File& f : opened->files()) {
    if (looks_like_model(f.bytes)) return read_model(f.bytes);
  }
  return proto::Unexpected{Fault{FaultKind::NotFound, 0, opened->files().size(), 0}};
}

// Where a small tile's centre lies from the centre of the square `map`, by the tile's numbers.
Point offset(MapId map, PieceNumber n) {
  const auto along = [&](std::uint8_t tile, std::uint8_t square) {
    const float first = static_cast<float>(square << map.last);
    return (static_cast<float>(tile) - first - static_cast<float>((1 << map.last) - 1) / 2) * kTile;
  };
  return {along(n.column, map.column), 0, along(n.row, map.row)};
}

float away(const Point& a, const Point& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

void count_part(const Placement::Part& part, const Placement& placement, MapId map, PlacedCounts& out) {
  ++out.parts;
  if (!finite(part.position) || !finite(part.turn) || !finite(part.scale)) {
    ++out.farther;
    return;
  }
  const float far = away(part.position, {});
  ++(far < 0.001f ? out.at_origin : far < 1 ? out.near_origin : out.farther);
  out.turned += part.turn == Point{} ? 0 : 1;
  out.scaled += part.scale == Point{1, 1, 1} ? 0 : 1;
  if (part.model < 0 || map.last > 2) return;
  const auto n = piece_number(placement.models[static_cast<std::size_t>(part.model)].name);
  if (n && away(part.position, offset(map, *n)) < 0.01f) ++out.as_numbered;
}

// Reads a map's placement file and the pieces it names; of the far view's only those for which `wanted` answers yes.
template <class Wanted>
std::vector<Loaded> load(const GameFiles& files, MapId map, MapCount& out, std::vector<std::uint32_t>& entities,
                         const Wanted& wanted) {
  std::vector<Loaded> loaded;
  out.map = map;
  const auto bytes = files.read(placement_path(map));
  if (!bytes) {
    out.fault = bytes.error();
    return loaded;
  }
  const auto placement = read_placement(*bytes);
  if (!placement) {
    out.fault = placement.error();
    return loaded;
  }
  out.version = placement->version;
  out.models = placement->models.size();
  out.parts = placement->parts.size();
  for (const Placement::Part& p : placement->parts) {
    ++out.by_type[std::min<std::size_t>(p.type, kPartTypes - 1)];
    if (p.entity != 0) entities.push_back(p.entity);
    if (p.type == kPiece) count_part(p, *placement, map, out.placed);
  }
  for (const Placement::Model& m : placement->models) {
    if (m.type != kPiece || !wanted(m.name)) continue;
    PieceCounts& c = out.pieces;
    ++c.named;
    const auto path = piece_path(map, m.name);
    if (!path) {
      ++c.odd_names;
      continue;
    }
    const auto binder = files.read(*path);
    if (!binder) {
      c.refused.add(binder.error());
      continue;
    }
    auto model = model_in(*binder);
    if (!model) {
      c.refused.add(model.error());
      continue;
    }
    ++c.read;
    for (const Model::Mesh& mesh : model->meshes) {
      ++c.meshes;
      if (mesh.fault) {
        ++c.faulty_meshes;
        if (!c.mesh_fault) c.mesh_fault = mesh.fault;
      }
      c.corners += mesh.corners.size();
      c.triangles += mesh.triangles.size() / 3;
      c.coarser_sets += mesh.coarser_sets;
      for (const Point& p : mesh.corners) c.height.add(p.y);
    }
    loaded.push_back({piece_number(m.name), std::move(*model)});
  }
  return loaded;
}

std::vector<Loaded> load(const GameFiles& files, MapId map, MapCount& out, std::vector<std::uint32_t>& entities) {
  return load(files, map, out, entities, [](std::string_view) { return true; });
}

// The nearest of the heights to `y`, as a difference.
std::optional<float> nearest(const std::vector<float>& heights, float y) {
  std::optional<float> best;
  for (const float h : heights) {
    if (!best || std::abs(h - y) < *best) best = std::abs(h - y);
  }
  return best;
}

Ground small_ground(const std::vector<Loaded>& pieces, PieceNumber tile) {
  Ground out(-kTile / 2, -kTile / 2, kTile / 2, kTile / 2);
  for (const Loaded& p : pieces) {
    if (p.number && p.number->column == tile.column && p.number->row == tile.row) out.add(p.model, {});
  }
  return out;
}

SquareCheck check_square(MapId map, const std::vector<Loaded>& pieces, const std::vector<Loaded>& far) {
  SquareCheck out;
  out.map = map;
  const int side = 1 << map.last;
  const float half = kTile * static_cast<float>(side) / 2;
  std::vector<float> here, there;

  // Seen from above, with every piece at the place its number gives.
  Ground all(-half, -half, half, half), behind(-half, -half, half, half);
  for (const Loaded& p : pieces) {
    if (p.number) all.add(p.model, offset(map, *p.number));
  }
  for (const Loaded& p : far) behind.add(p.model, {});
  Steps far_steps;
  for (float z = 2 - half; z < half; z += 4) {
    for (float x = 2 - half; x < half; x += 4) {
      ++out.samples;
      all.heights(x, z, here);
      if (here.empty()) continue;
      ++out.covered;
      const float top = *std::max_element(here.begin(), here.end());
      out.top.add(top);
      behind.heights(x, z, there);
      if (const auto step = nearest(there, top)) far_steps.add(*step);
    }
  }
  out.far = far_steps.sum();

  // Along the borders between two small tiles, each with its own pieces alone.
  std::vector<Ground> tiles;
  const auto tile = [&](int column, int row) -> const Ground& {
    return tiles[static_cast<std::size_t>(row * side + column)];
  };
  out.full = all.full() || behind.full();
  for (int row = 0; row < side; ++row) {
    for (int column = 0; column < side; ++column) {
      tiles.push_back(small_ground(pieces, {static_cast<std::uint8_t>((map.column << map.last) + column),
                                            static_cast<std::uint8_t>((map.row << map.last) + row), 0}));
      out.full = out.full || tiles.back().full();
    }
  }
  Steps edges;
  const auto step = [&](const Ground& a, float ax, float az, const Ground& b, float bx, float bz) {
    ++out.edge_samples;
    a.heights(ax, az, here);
    b.heights(bx, bz, there);
    std::optional<float> best;
    for (const float y : here) {
      if (const auto one = nearest(there, y); one && (!best || *one < *best)) best = one;
    }
    if (best) edges.add(*best);
  };
  constexpr float kHalf = kTile / 2;
  for (int row = 0; row < side; ++row) {
    for (int column = 0; column < side; ++column) {
      for (float at = 1 - kHalf; at < kHalf; at += 2) {
        if (column + 1 < side) step(tile(column, row), kHalf, at, tile(column + 1, row), -kHalf, at);
        if (row + 1 < side) step(tile(column, row), at, kHalf, tile(column, row + 1), at, -kHalf);
      }
    }
  }
  out.edges = edges.sum();
  return out;
}

LevelCheck check_level(MapId small, const std::vector<Loaded>& finest, std::uint8_t level,
                       const std::vector<Loaded>& coarser) {
  LevelCheck out;
  out.tile = small;
  out.against = level;
  const PieceNumber tile{small.column, small.row, 0};
  const Ground fine = small_ground(finest, tile), coarse = small_ground(coarser, tile);
  std::vector<float> here, there;
  Steps steps;
  for (float z = 2 - kTile / 2; z < kTile / 2; z += 4) {
    for (float x = 2 - kTile / 2; x < kTile / 2; x += 4) {
      fine.heights(x, z, here);
      if (here.empty()) continue;
      coarse.heights(x, z, there);
      if (const auto step = nearest(there, *std::max_element(here.begin(), here.end()))) steps.add(*step);
    }
  }
  out.steps = steps.sum();
  return out;
}

ImageCount check_images(const GameFiles& files, std::uint8_t area, const MapPlan& plan) {
  ImageCount out;
  out.area = area;
  std::array<std::array<std::bitset<256>, 3>, 2> seen;
  for (std::uint8_t column = 0; column < plan.image_columns; ++column) {
    for (std::uint8_t row = 0; row < plan.image_rows; ++row) {
      const auto bytes = files.read(area_image_path({area, column, row, 2}));
      if (!bytes) {
        if (bytes.error().kind == FaultKind::NotFound) continue;  // most squares are sea
        ++out.squares;
        out.refused.add(bytes.error());
        continue;
      }
      ++out.squares;
      const auto binder = open_binder(*bytes);
      if (!binder) {
        out.refused.add(binder.error());
        continue;
      }
      std::size_t number = 0;
      for (const Binder::File& f : binder->files()) {
        const auto image = read_bmp(f.bytes);
        if (!image) {
          out.refused.add(image.error());
          continue;
        }
        ++out.images;
        if (image->width != 256 || image->height != 256 || image->format != PixelFormat::Bgr8 ||
            number >= seen.size()) {
          ++out.odd;
          continue;
        }
        auto& channels = seen[number++];
        for (std::uint32_t y = 0; y < image->height; ++y) {
          for (std::uint32_t x = 0; x < image->width; ++x) {
            const Image::Colour c = image->at(x, y);
            channels[0].set(c.red);
            channels[1].set(c.green);
            channels[2].set(c.blue);
          }
        }
      }
    }
  }
  for (std::size_t i = 0; i < seen.size(); ++i) {
    for (std::size_t c = 0; c < 3; ++c) out.values[i][c] = seen[i][c].count();
  }
  return out;
}

// A tile's place and variant as one number that sorts by sheet, level, place and variant.
constexpr std::uint64_t key(const TileName& t) noexcept {
  return std::uint64_t{t.sheet} << 56 | std::uint64_t{t.level} << 48 | std::uint64_t{t.column} << 40 |
         std::uint64_t{t.row} << 32 | t.variant;
}

struct Sheets {
  std::vector<SheetCount>& all;
  SheetCount& of(std::uint8_t sheet, std::uint8_t level) {
    const auto at = std::find_if(all.begin(), all.end(),
                                 [&](const SheetCount& s) { return s.sheet == sheet && s.level == level; });
    if (at != all.end()) return *at;
    all.push_back({});
    all.back().sheet = sheet;
    all.back().level = level;
    return all.back();
  }
};

struct Masked {
  std::uint64_t place = 0;  // key() without the variant
  std::uint32_t pieces = 0;
};

// Also hands back the keys of the variants that have all of their place's pieces.
void check_masks(const GameFiles& files, const std::vector<std::uint64_t>& keys, TileCheck& out,
                 std::vector<std::uint64_t>& whole) {
  const auto bytes = files.read(kTileMasksPath);
  if (!bytes) {
    out.mask_fault = bytes.error();
    return;
  }
  const auto binder = open_binder(*bytes);
  if (!binder) {
    out.mask_fault = binder.error();
    return;
  }
  constexpr int kMostPieces = 16;  // of one tile: 65,536 variants
  std::vector<Masked> masked;
  std::array<bool, 100> covered{};  // the sheets that have a mask file
  Sheets sheets{out.sheets};
  std::array<std::uint8_t, 100> last_level{};
  for (const Binder::File& f : binder->files()) {
    const auto sheet = mask_sheet(binder->name(f));
    if (!sheet) continue;
    const auto masks = read_tile_masks(f.bytes);
    if (!masks) {
      out.mask_fault = masks.error();
      continue;
    }
    ++out.mask_files;
    covered[*sheet] = true;
    for (const TileMask& m : masks->tiles) {
      SheetCount& s = sheets.of(*sheet, m.level);
      last_level[*sheet] = std::max(last_level[*sheet], m.level);
      ++s.entries;
      const std::uint64_t place = key({*sheet, m.level, m.column, m.row, 0});
      masked.push_back({place, m.exists ? m.pieces : 0});
      if (!m.exists) continue;
      ++s.existing;
      whole.push_back(place | m.pieces);
      if (const int pieces = std::popcount(m.pieces); pieces > kMostPieces) {
        out.mask_fault = Fault{FaultKind::TooLarge, 0, static_cast<std::uint64_t>(pieces), kMostPieces};
        continue;
      }
      for (std::uint32_t subset = m.pieces;; subset = (subset - 1) & m.pieces) {
        ++s.wanted;
        s.there += std::binary_search(keys.begin(), keys.end(), place | subset) ? 1 : 0;
        if (subset == 0) break;
      }
    }
  }
  std::sort(masked.begin(), masked.end(), [](const Masked& a, const Masked& b) { return a.place < b.place; });
  std::uint64_t last = ~std::uint64_t{0};
  for (const std::uint64_t k : keys) {
    const auto sheet = static_cast<std::uint8_t>(k >> 56), level = static_cast<std::uint8_t>(k >> 48);
    if (!covered[sheet] || level > last_level[sheet]) continue;
    const std::uint64_t place = k & ~std::uint64_t{0xffff'ffff};
    const auto at = std::lower_bound(masked.begin(), masked.end(), place,
                                     [](const Masked& m, std::uint64_t p) { return m.place < p; });
    const std::uint32_t pieces = at != masked.end() && at->place == place ? at->pieces : 0;
    const auto variant = static_cast<std::uint32_t>(k);
    if ((variant & ~pieces) == 0 && at != masked.end() && at->place == place) continue;
    SheetCount& s = sheets.of(sheet, level);
    ++s.left_over;
    s.left_over_places += place != last ? 1 : 0;
    last = place;
  }
}

void look_at_tiles(const GameFiles& files, const Binder& list, const Entry& data, const MapOptions& options,
                   TileCheck& out) {
  const Clock::time_point deadline = Clock::now() + options.tiles;
  std::vector<std::uint32_t> order(list.files().size());
  std::iota(order.begin(), order.end(), 0u);
  std::mt19937_64 rng(options.seed);
  std::shuffle(order.begin(), order.end(), rng);
  std::vector<TileCheck::Kind> kinds;
  for (const std::uint32_t n : order) {
    if (out.looked >= options.most_tiles || Clock::now() >= deadline) break;
    ++out.looked;
    const Binder::File& f = list.files()[n];
    const auto bytes = files.read_inner(data, f.at, f.stored);
    if (!bytes) {
      out.refused.add(bytes.error());
      continue;
    }
    const auto pack = open_textures(*bytes);
    if (!pack) {
      out.refused.add(pack.error());
      continue;
    }
    const auto own = tile_name(list.name(f));
    for (const Texture& t : *pack) {
      ++out.textures;
      out.same_name += own && tile_name(t.name) == own ? 1 : 0;
      const auto image = read_dds(t.file);
      if (!image) {
        out.refused.add(image.error());
        continue;
      }
      out.bytes += image->pixels.size();
      out.most_levels = std::max(out.most_levels, image->levels);
      const auto at = std::find_if(kinds.begin(), kinds.end(), [&](const TileCheck::Kind& k) {
        return k.format == image->format && k.code == image->code && k.width == image->width &&
               k.height == image->height;
      });
      if (at != kinds.end()) {
        ++at->count;
      } else if (kinds.size() < 1'000) {
        kinds.push_back({image->format, image->code, image->width, image->height, 1});
      } else {
        ++out.other_kinds;
      }
    }
  }
  std::stable_sort(kinds.begin(), kinds.end(), [](const auto& a, const auto& b) { return a.count > b.count; });
  for (const TileCheck::Kind& k : kinds) {
    if (out.kinds.size() < TileCheck::kMostKinds) {
      out.kinds.push_back(k);
    } else {
      out.other_kinds += k.count;
    }
  }
}

}  // namespace

namespace {

struct Picture {
  std::uint32_t width = 0, height = 0;
  std::vector<std::uint8_t> pixels;  // red, green, blue and alpha
  [[nodiscard]] const std::uint8_t* at(std::uint32_t x, std::uint32_t y) const noexcept {
    return pixels.data() + (std::size_t{y} * width + x) * 4;
  }
};

// Two lines of pixels, each from a place on in steps of (dx, dy).
struct Line {
  const Picture& of;
  std::uint32_t x, y;
};
void compare(const Line& a, const Line& b, std::uint32_t dx, std::uint32_t dy, std::uint32_t count,
             JoinCheck::Steps& out) {
  ++out.pairs;
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::uint8_t* const p = a.of.at(a.x + i * dx, a.y + i * dy);
    const std::uint8_t* const q = b.of.at(b.x + i * dx, b.y + i * dy);
    if (p[3] < 250 || q[3] < 250) continue;
    ++out.points;
    for (int part = 0; part < 3; ++part) out.total += static_cast<std::uint64_t>(std::abs(p[part] - q[part]));
  }
}

void check_joins(const GameFiles& files, const Binder& list, const Entry& data, std::vector<std::uint64_t> whole,
                 const MapOptions& options, JoinCheck& out) {
  const Clock::time_point deadline = Clock::now() + options.tiles;
  std::vector<std::pair<std::uint64_t, std::uint32_t>> places;
  for (std::uint32_t i = 0; i < list.files().size(); ++i) {
    if (const auto name = tile_name(list.name(list.files()[i]))) places.emplace_back(key(*name), i);
  }
  std::sort(places.begin(), places.end());
  const auto picture = [&](std::uint64_t tile) -> std::optional<Picture> {
    const auto at = std::lower_bound(places.begin(), places.end(), std::pair{tile, 0u});
    if (at == places.end() || at->first != tile) return std::nullopt;
    const Binder::File& f = list.files()[at->second];
    const auto refuse = [&](const Fault& fault) {
      out.refused.add(fault);
      return std::nullopt;
    };
    const auto bytes = files.read_inner(data, f.at, f.stored);
    if (!bytes) return refuse(bytes.error());
    const auto pack = open_textures(*bytes);
    if (!pack || pack->empty()) return refuse(pack ? Fault{FaultKind::NotFound, 0, 0, 1} : pack.error());
    const auto image = read_dds(pack->front().file);
    if (!image) return refuse(image.error());
    const Clock::time_point begin = Clock::now();
    auto pixels = to_rgba(*image);
    out.micros += static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - begin).count());
    if (!pixels) return refuse(pixels.error());
    if (image->width < 2 || image->height < 2) return std::nullopt;
    ++out.decoded;
    return Picture{image->width, image->height, std::move(*pixels)};
  };

  std::erase_if(whole, [](std::uint64_t k) { return static_cast<std::uint8_t>(k >> 48) != 0; });  // level 0 alone
  std::sort(whole.begin(), whole.end());
  std::vector<std::uint64_t> order = whole;
  std::mt19937_64 rng(options.seed);
  std::shuffle(order.begin(), order.end(), rng);
  for (const std::uint64_t tile : order) {
    if (out.tiles >= options.most_joins || Clock::now() >= deadline) break;
    ++out.tiles;
    const auto own = picture(tile);
    if (!own) continue;
    const auto next = [&](std::uint64_t place) {
      const auto at = std::lower_bound(whole.begin(), whole.end(), place);
      std::optional<Picture> p;
      if (at != whole.end() && *at >> 32 == place >> 32) p = picture(*at);
      if (p && (p->width != own->width || p->height != own->height)) p.reset();
      return p;
    };
    const std::uint32_t w = own->width, h = own->height;
    compare({*own, w / 2 - 1, 0}, {*own, w / 2, 0}, 0, 1, h, out.inside);
    compare({*own, 0, h / 2 - 1}, {*own, 0, h / 2}, 1, 0, w, out.inside);
    const std::uint64_t place = tile >> 32 << 32;
    if (const auto p = next(place + (std::uint64_t{1} << 40))) {
      compare({*own, w - 1, 0}, {*p, 0, 0}, 0, 1, h, out.right);
    }
    if (const auto p = next(place + (std::uint64_t{1} << 32))) {
      compare({*own, 0, 0}, {*p, 0, h - 1}, 1, 0, w, out.above);
      compare({*own, 0, h - 1}, {*p, 0, 0}, 1, 0, w, out.wrong_way);
    }
  }
}

}  // namespace

TileCheck check_tiles(const GameFiles& files, const MapOptions& options) {
  TileCheck out;
  const auto list_bytes = files.read(kTilesPath);
  const auto data = files.find(kTileBytesPath);
  if (!list_bytes || !data) {
    out.fault = list_bytes ? data.error() : list_bytes.error();
    return out;
  }
  const auto list = open_split_binder(*list_bytes, data->stored());
  if (!list) {
    out.fault = list.error();
    return out;
  }
  out.files = list->files().size();
  std::vector<std::uint64_t> keys;
  for (const Binder::File& f : list->files()) {
    if (const auto name = tile_name(list->name(f))) {
      keys.push_back(key(*name));
    } else {
      ++out.odd_names;
    }
  }
  std::sort(keys.begin(), keys.end());
  Sheets sheets{out.sheets};
  std::uint64_t last = ~std::uint64_t{0};
  for (const std::uint64_t k : keys) {
    SheetCount& s = sheets.of(static_cast<std::uint8_t>(k >> 56), static_cast<std::uint8_t>(k >> 48));
    ++s.files;
    s.places += k >> 32 != last ? 1 : 0;
    last = k >> 32;
  }
  std::vector<std::uint64_t> whole;
  check_masks(files, keys, out, whole);
  std::sort(out.sheets.begin(), out.sheets.end(), [](const SheetCount& a, const SheetCount& b) {
    return a.sheet != b.sheet ? a.sheet < b.sheet : a.level < b.level;
  });
  look_at_tiles(files, *list, *data, options, out);
  check_joins(files, *list, *data, std::move(whole), options, out.joins);
  return out;
}

MapPlan usual_plan() {
  MapPlan p;
  p.squares.push_back({{60, 10, 9, 2}, {60, 42, 36, 0}, MapId{60, 21, 18, 1}, {60, 0, 0, 99}});
  p.squares.push_back({{61, 12, 10, 2}, {61, 48, 40, 0}, std::nullopt, {61, 0, 0, 99}});
  p.others.push_back({12, 3, 0, 0});
  p.image_areas = {60, 61};
  return p;
}

MapCheck check_map(const GameFiles& files, const MapPlan& plan, const MapOptions& options) {
  const Clock::time_point begin = Clock::now();
  const auto tell = [&](Word what) {
    if (options.tell != nullptr) options.tell(what);
  };
  MapCheck out;
  for (const MapSquare& s : plan.squares) {
    tell("reading a square of the open world, a tile of it and the far view");
    const auto read = [&](MapId map) {
      out.maps.push_back({});
      return load(files, map, out.maps.back(), out.entities);
    };
    const std::vector<Loaded> large = read(s.large), small = read(s.small);
    const std::vector<Loaded> middle = s.middle ? read(*s.middle) : std::vector<Loaded>{};
    out.maps.push_back({});
    // The far view's own piece of this square: 90, the column and the row.
    const auto far = load(files, s.far, out.maps.back(), out.entities, [&](std::string_view name) {
      const auto n = piece_number(name);
      return n && n->column == 90 && n->row == s.large.column && n->piece == s.large.row;
    });
    out.squares.push_back(check_square(s.large, large, far));
    if (s.middle) out.levels.push_back(check_level(s.small, small, 1, middle));
    out.levels.push_back(check_level(s.small, small, 2, large));
  }
  for (const MapId map : plan.others) {
    tell("reading a map under the ground");
    out.maps.push_back({});
    (void)load(files, map, out.maps.back(), out.entities);
  }
  tell("reading the images of the areas");
  for (const std::uint8_t area : plan.image_areas) out.images.push_back(check_images(files, area, plan));
  tell("reading the list of map tiles, their masks and a sample of them");
  out.tiles = check_tiles(files, options);
  out.millis = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begin).count());
  return out;
}

bool MapCheck::complete() const noexcept {
  const auto whole = [](const MapCount& m) {
    return !m.fault && m.pieces.named != 0 && m.pieces.read == m.pieces.named && m.pieces.faulty_meshes == 0;
  };
  const auto ground = [](const SquareCheck& s) { return s.covered != 0 && s.edges.samples != 0 && !s.full; };
  const auto pictures = [](const ImageCount& i) { return i.images != 0 && i.odd == 0 && i.refused.all() == 0; };
  return !maps.empty() && std::all_of(maps.begin(), maps.end(), whole) &&
         std::all_of(squares.begin(), squares.end(), ground) && std::all_of(images.begin(), images.end(), pictures) &&
         !tiles.fault && !tiles.mask_fault && tiles.looked != 0 && tiles.refused.all() == 0 &&
         tiles.joins.refused.all() == 0 &&
         (!scripts || scripts->complete());
}

}  // namespace en::dk::cmd
