#include "reader.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>

#include "en/dk/characters.hpp"
#include "en/dk/map_area.hpp"
#include "en/dk/model.hpp"
#include "en/dk/own_words.hpp"
#include "en/dk/pixels.hpp"
#include "en/dk/placement.hpp"
#include "en/dk/talk_leads.hpp"
#include "en/dk/talk_rows.hpp"
#include "en/dk/tile_mask.hpp"
#include "en/dk/silent_voices.hpp"
#include "en/dk/voice_sound.hpp"
#include "choices.hpp"
#include "next.hpp"
#include "shipped_texts.hpp"
#include "told.hpp"

namespace en::dk::child {
namespace {

using messages::Outcome;
using proto::Unexpected;

constexpr std::string_view kLanguage = "engus";
constexpr MapId kSample{60, 42, 36, 0};  // the map whose placement file and first model the self-test reads
// The menus' texts that a talk's lists and questions name by number: the game's own first, then the expansion's.
constexpr std::array<std::int32_t, 3> kChosenTables = {33, 366, 466};
constexpr std::uint32_t kPiece = 0;      // the placement file's type of a map's own piece

constexpr Limits limits() noexcept {
  Limits out;
  out.max_stored = out.max_unpacked = std::uint64_t{64} << 20;
  return out;
}

// A pack of textures, a character's model or the list of all materials (74 MiB in 2.7.2.0) may be larger, though not as
// large as the whole process may be.
constexpr Limits large_limits() noexcept {
  Limits out;
  out.max_stored = out.max_unpacked = std::uint64_t{256} << 20;
  return out;
}

std::uint32_t millimetres(float low, float high) noexcept {
  return static_cast<std::uint32_t>(std::min((double{high} - double{low}) * 1'000 + 0.5, double{messages::kMostLength}));
}
Unexpected<Outcome> no(const Fault& fault) { return Unexpected{word(fault.kind)}; }

template <class T>
Outcome outcome(const proto::Expected<T, Outcome>& read) {
  return read ? Outcome::Ok : read.error();
}

std::uint8_t sheet_of(messages::Map map) noexcept {
  return map == messages::Map::Base ? 0 : map == messages::Map::Under ? 1 : 10;
}
TextBinder binder_of(messages::Binder binder) noexcept {
  return binder == messages::Binder::Items ? TextBinder::Items : TextBinder::Menus;
}

messages::PackFound::Format format_of(PixelFormat format) noexcept {
  using Format = messages::PackFound::Format;
  switch (format) {
    case PixelFormat::Bc1: return Format::Bc1;
    case PixelFormat::Bc2: return Format::Bc2;
    case PixelFormat::Bc3: return Format::Bc3;
    case PixelFormat::Bc4: return Format::Bc4;
    case PixelFormat::Bc5: return Format::Bc5;
    case PixelFormat::Bc6: return Format::Bc6;
    case PixelFormat::Bc7: return Format::Bc7;
    case PixelFormat::Rgba8: return Format::Rgba8;
    case PixelFormat::Bgra8: return Format::Bgra8;
    case PixelFormat::Bgr8: return Format::Bgr8;
    case PixelFormat::Other: break;
  }
  return Format::Other;
}

// A name for the page: a control character would break its line.
std::string shown(std::string name) {
  for (char& c : name) {
    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) c = ' ';
  }
  return name;
}

bool is_spoken(std::int32_t table) noexcept {
  return std::find(kSpokenTables.begin(), kSpokenTables.end(), table) != kSpokenTables.end();
}

bool before(const TileName& a, const TileName& b) noexcept { return tile_key(a) < tile_key(b); }

}  // namespace

proto::Expected<Reader, Outcome> Reader::open(const std::filesystem::path& executable) {
  // An archive keeps the bound for what it stores from here on; each reading has its own for what comes out unpacked.
  auto game = open_player_game(executable, large_limits());
  if (!game) return no(game.error());
  return Reader(std::move(*game));
}

messages::Ready Reader::ready(std::string label, bool lowered) const {
  messages::Ready out;
  out.label = std::move(label);
  out.game = game_.version;
  out.archives = static_cast<std::uint32_t>(game_.install.archives());
  out.usable = static_cast<std::uint32_t>(game_.usable());
  out.oodle = game_.oodle_fault ? word(game_.oodle_fault->kind) : Outcome::Ok;
  out.lowered = lowered;
  return out;
}

GameFiles Reader::files() const noexcept { return {game_.install, game_.oodle.get(), limits()}; }

Reader::Read<std::vector<TileName>> Reader::whole_tiles() const {
  const auto bytes = files().read(kTileMasksPath);
  if (!bytes) return no(bytes.error());
  const auto binder = open_binder(*bytes, limits());
  if (!binder) return no(binder.error());
  std::vector<TileName> out;
  for (const Binder::File& f : binder->files()) {
    const auto sheet = mask_sheet(binder->name(f));
    if (!sheet || (*sheet != 0 && *sheet != 1 && *sheet != 10)) continue;
    const auto masks = read_tile_masks(f.bytes);
    if (!masks) return no(masks.error());
    for (const TileMask& m : masks->tiles) {
      if (m.exists && m.level < messages::kPlaces.size()) out.push_back({*sheet, m.level, m.column, m.row, m.pieces});
    }
  }
  if (out.empty()) return Unexpected{Outcome::NotFound};
  std::sort(out.begin(), out.end(), before);
  return out;
}

Reader::Read<const Reader::Drawn*> Reader::drawn() {
  if (!drawn_) {
    auto names = whole_tiles();
    if (!names) return Unexpected{names.error()};
    auto tiles = MapTiles::open(files());
    if (!tiles) return no(tiles.error());
    std::erase_if(*names, [&](const TileName& tile) { return !tiles->has(tile); });
    drawn_.emplace(Drawn{std::move(*tiles), std::move(*names)});
  }
  return &*drawn_;
}

Reader::Read<messages::TileDrawn> Reader::draw(const TileName& tile) {
  const auto map = drawn();
  if (!map) return Unexpected{map.error()};
  const auto picture = (*map)->tiles.read(files(), tile);
  if (!picture) return no(picture.error());
  const dk::Image& image = picture->image;
  if (image.width != messages::kTileSide || image.height != messages::kTileSide) {
    return Unexpected{Outcome::Unsupported};
  }
  auto pixels = to_rgba(image);
  if (!pixels) return no(pixels.error());
  const auto seen = keep_map(tile, image.width, image.height, *pixels);
  if (!seen) return no(seen.error());
  messages::TileDrawn out;
  out.seen = static_cast<std::uint32_t>(*seen);
  if (*seen != 0) out.pixels.assign(pixels->begin(), pixels->end());
  return out;
}

// The newest layer's binder, which holds the older ones' tables too (0013 §12.3): an expansion's, where the player has
// the file, or the base game's.
Reader::Read<const Reader::Texts*> Reader::texts(TextBinder binder) {
  if (texts_ && texts_->binder == binder) return &*texts_;
  texts_.reset();
  for (const TextLayer layer : {TextLayer::Second, TextLayer::First, TextLayer::Base}) {
    auto bytes = files().read(text_path(kLanguage, binder, layer));
    if (!bytes && bytes.error().kind == FaultKind::NotFound) continue;
    if (!bytes) return no(bytes.error());
    Texts out{binder, std::move(*bytes), {}, 0};
    const auto opened = open_binder(out.bytes, limits());
    if (!opened) return no(opened.error());
    for (const Binder::File& f : opened->files()) {
      auto table = TextTable::open(f.bytes);
      if (table && f.id >= 0) out.tables.push_back({f.id, std::move(*table)});  // a table is known by its number alone
      else ++out.refused;
    }
    return &texts_.emplace(std::move(out));
  }
  return Unexpected{Outcome::NotFound};
}

std::optional<std::string> Reader::Texts::words(std::span<const std::int32_t> in, std::int32_t number) const {
  for (const std::int32_t table : in) {
    for (const Table& t : tables) {
      if (t.number != table) continue;
      if (auto words = t.table.text(number); words && !words->empty()) return words;
    }
  }
  return std::nullopt;
}

Reader::Read<const Icons*> Reader::icons() {
  if (!icons_) {
    auto read = Icons::open(files());
    if (!read) return no(read.error());
    icons_.emplace(std::move(*read));
  }
  return &*icons_;
}

// The pack under the number, which has to be there. One is kept: the page asks for its tiles one after the other.
Reader::Read<const Reader::OnePack*> Reader::pack(std::uint32_t number) {
  if (pack_ && pack_->number == number) return &*pack_;
  pack_.reset();
  const auto list = icons();
  if (!list) return Unexpected{list.error()};
  const Icons::Place* const place = (*list)->find(number);
  if (place == nullptr) return Unexpected{Outcome::NotFound};
  auto bytes = (*list)->read({game_.install, game_.oodle.get(), large_limits()}, *place);
  if (!bytes) return no(bytes.error());
  OnePack out{number, std::move(*bytes), {}, 0};
  const auto textures = open_textures(out.bytes);
  if (!textures) return no(textures.error());
  for (const Texture& t : *textures) {
    if (out.pictures.size() == messages::kMostImages) {
      ++out.more;
      continue;
    }
    Picture& picture = out.pictures.emplace_back(Picture{shown(t.name), Outcome::Ok, {}});
    const auto image = read_dds(t.file);
    if (!image) {
      picture.why = word(image.error().kind);
      continue;
    }
    picture.image = *image;
    if (image->format != PixelFormat::Bc1 && image->format != PixelFormat::Bc7) picture.why = Outcome::Unsupported;
  }
  return &pack_.emplace(std::move(out));
}

Reader::Read<const std::vector<std::uint16_t>*> Reader::characters() {
  if (!characters_) {
    game_.install.keep_rows();  // each number is looked up
    auto read = characters_with_model(files());
    if (!read) return no(read.error());
    characters_.emplace(std::move(*read));
  }
  return &*characters_;
}

// What the models' colours are found by: a hundred MiB, and read for the first model alone.
const Materials* Reader::materials() {
  if (!materials_known_) {
    auto read = Materials::open({game_.install, game_.oodle.get(), large_limits()});
    if (read) materials_.emplace(std::move(*read));
    materials_known_ = true;
  }
  return materials_ ? &*materials_ : nullptr;
}

// The character's model, which has to be there. One is kept, as a pack is.
Reader::Read<Reader::OneModel*> Reader::model(std::uint32_t number) {
  if (model_ && model_->number == number) return model_.get();
  model_.reset();
  const auto list = characters();
  if (!list) return Unexpected{list.error()};
  if (number > 9'999 || !std::binary_search((*list)->begin(), (*list)->end(), number)) return Unexpected{Outcome::NotFound};
  const GameFiles large{game_.install, game_.oodle.get(), large_limits()};
  const auto character = static_cast<std::uint16_t>(number);
  const auto binder = large.read(character_model_path(character));
  if (!binder) return no(binder.error());
  auto read = model_in(*binder, ModelParts::Colours);
  if (!read) return no(read.error());
  auto one = std::make_unique<OneModel>();
  one->number = number;
  one->normals = model_normals(*read);
  one->colours = ModelColours(large, materials(), character, *binder, *read);
  one->model = std::move(*read);
  model_ = std::move(one);
  return model_.get();
}

// How a map's placement file reads, or the first of its own pieces that has a model.
Outcome Reader::piece_of(MapId map, bool model) const {
  const auto bytes = files().read(placement_path(map));
  if (!bytes) return word(bytes.error().kind);
  const auto placement = read_placement(*bytes);
  if (!placement) return word(placement.error().kind);
  if (!model) return Outcome::Ok;
  for (const Placement::Model& m : placement->models) {
    const auto path = m.type == kPiece ? piece_path(map, m.name) : std::nullopt;
    if (!path) continue;
    const auto binder = files().read(*path);
    if (!binder) return word(binder.error().kind);
    const auto read = model_in(*binder);
    return read ? Outcome::Ok : word(read.error().kind);
  }
  return Outcome::NotFound;
}

messages::Answer Reader::reply(const messages::Check& question) {
  using messages::Part;
  const auto begin = std::chrono::steady_clock::now();
  messages::Checked out;
  out.id = question.id;
  const auto part = [&out](Part p) -> Outcome& { return out.parts[static_cast<std::size_t>(p)]; };
  // Read anew: what is kept from before says nothing of how the files are now.
  drawn_.reset(), texts_.reset(), icons_.reset(), pack_.reset(), characters_.reset(), model_.reset();
  materials_.reset(), materials_known_ = false;
  part(Part::Masks) = outcome(whole_tiles());
  const auto tiles = MapTiles::open(files());
  part(Part::Tiles) = tiles ? Outcome::Ok : word(tiles.error().kind);
  const auto map = drawn();
  part(Part::Tile) = !map                      ? map.error()
                     : (*map)->names.empty() ? Outcome::NotFound
                                             : outcome(draw((*map)->names.front()));
  for (const auto& [p, binder] : {std::pair{Part::Items, TextBinder::Items}, {Part::Menus, TextBinder::Menus}}) {
    const auto read = texts(binder);
    part(p) = !read                        ? read.error()
              : (*read)->refused != 0     ? Outcome::Unsupported
              : (*read)->tables.empty() ? Outcome::NotFound
                                        : Outcome::Ok;
  }
  part(Part::Placement) = piece_of(kSample, false);
  part(Part::Model) = piece_of(kSample, true);
  const auto took = std::chrono::steady_clock::now() - begin;
  out.millis = static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(took).count());
  return out;
}

messages::Answer Reader::reply(const messages::Maps& question) {
  const auto map = drawn();
  if (!map) return messages::Fault{question.id, map.error()};
  const auto count = [&](messages::Map m) {
    const auto& names = (*map)->names;
    return static_cast<std::uint32_t>(std::count_if(
        names.begin(), names.end(), [&](const TileName& t) { return t.sheet == sheet_of(m) && t.level == 0; }));
  };
  return messages::MapsFound{question.id, count(messages::Map::Base), count(messages::Map::Under),
                             count(messages::Map::Expansion)};
}

messages::Answer Reader::reply(const messages::Tile& question) {
  const auto map = drawn();
  if (!map) return messages::Fault{question.id, map.error()};
  // The game counts a tile's row from below.
  const std::uint32_t row = messages::kPlaces[question.level] - 1 - question.row;
  const TileName place{sheet_of(question.map), static_cast<std::uint8_t>(question.level),
                       static_cast<std::uint8_t>(question.column), static_cast<std::uint8_t>(row), 0};
  const auto& names = (*map)->names;
  const auto at = std::lower_bound(names.begin(), names.end(), place, before);
  if (at == names.end() || tile_key(*at) - at->variant != tile_key(place)) {
    return messages::TileDrawn{question.id, 0, {}};  // no map there
  }
  auto drawn = draw(*at);
  if (!drawn) return messages::Fault{question.id, drawn.error()};
  drawn->id = question.id;
  return std::move(*drawn);
}

messages::Answer Reader::reply(const messages::Tables& question) {
  const auto read = texts(binder_of(question.binder));
  if (!read) return messages::Fault{question.id, read.error()};
  if ((*read)->tables.size() > messages::kMostTables) return messages::Fault{question.id, Outcome::TooLarge};
  messages::TablesFound out;
  out.id = question.id;
  out.refused = (*read)->refused;
  for (const Table& t : (*read)->tables) {
    out.tables.push_back({t.number, t.table.numbers(), t.table.numbers() - t.table.without_text()});
  }
  return out;
}

messages::Answer Reader::reply(const messages::Text& question) {
  using Has = messages::TextFound::Has;
  const auto read = texts(binder_of(question.binder));
  if (!read) return messages::Fault{question.id, read.error()};
  const auto& tables = (*read)->tables;
  const auto at =
      std::find_if(tables.begin(), tables.end(), [&](const Table& t) { return t.number == question.table; });
  if (at == tables.end()) return messages::Fault{question.id, Outcome::NotFound};
  const TextTable& table = at->table;
  messages::TextFound out;
  out.id = question.id;
  if (auto text = table.text(question.number)) {
    out.has = Has::Text;
    out.text = std::move(*text);
  } else {
    out.has = table.has(question.number) == TextTable::Has::NoNumber ? Has::NoNumber : Has::NoText;
  }
  table.each([&](std::int32_t number) {
    if (number == question.number || (number > question.number && out.after)) return;
    if (table.has(number) != TextTable::Has::Text) return;
    (number < question.number ? out.before : out.after) = number;
  });
  return out;
}

messages::Answer Reader::reply(const messages::Packs& question) {
  const auto list = icons();
  if (!list) return messages::Fault{question.id, list.error()};
  const auto places = (*list)->places();
  messages::PacksFound out{question.id, static_cast<std::uint32_t>(places.size()), std::nullopt};
  if (!places.empty()) out.first = places.front().number;
  return out;
}

messages::Answer Reader::reply(const messages::Pack& question) {
  using Quality = messages::PackFound::Quality;
  const auto list = icons();
  if (!list) return messages::Fault{question.id, list.error()};
  messages::PackFound out;
  out.id = question.id;
  out.before = (*list)->before(question.number);
  out.after = (*list)->after(question.number);
  const Icons::Place* const place = (*list)->find(question.number);
  if (place == nullptr) return out;
  out.quality = place->low ? Quality::Low : Quality::High;
  const auto read = pack(question.number);
  if (!read) {
    out.why = read.error();
    return out;
  }
  for (const Picture& p : (*read)->pictures) {
    auto& image = out.images.emplace_back();
    image.name = p.name;
    image.format = format_of(p.image.format);
    if (p.image.width == 0) continue;  // not even its head could be read
    image.width = p.image.width, image.height = p.image.height, image.stored = p.image.levels;
    if (p.why == Outcome::Ok) image.levels = messages::levels_of(image.width, image.height);
  }
  out.more = (*read)->more;
  return out;
}

messages::Answer Reader::reply(const messages::Image& question) {
  const auto read = pack(question.number);
  if (!read) return messages::Fault{question.id, read.error()};
  if (question.image >= (*read)->pictures.size()) return messages::Fault{question.id, Outcome::NotFound};
  const Picture& picture = (*read)->pictures[question.image];
  if (picture.why != Outcome::Ok) return messages::Fault{question.id, picture.why};
  const std::uint32_t width = picture.image.width, height = picture.image.height;
  if (question.level >= messages::levels_of(width, height)) return messages::Fault{question.id, Outcome::NotFound};
  messages::ImageDrawn out{question.id, 0, {}};
  if (question.column >= messages::tiles_along(width, question.level) ||
      question.row >= messages::tiles_along(height, question.level)) {
    return out;  // past its edge
  }
  const auto tile = picture_tile(picture.image, question.level, question.column, question.row,
                                 std::uint32_t{messages::kTileSide});
  if (!tile) return messages::Fault{question.id, word(tile.error().kind)};
  out.seen = tile->seen;
  if (out.seen != 0) out.pixels.assign(tile->pixels.begin(), tile->pixels.end());
  return out;
}

// Its pack is not kept, and the one that a page looks at stays: a grid asks for one after the other, each once.
messages::Answer Reader::reply(const messages::Small& question) {
  const auto list = icons();
  if (!list) return messages::Fault{question.id, list.error()};
  const Icons::Place* const place = (*list)->find_low(question.number);
  if (place == nullptr) return messages::Fault{question.id, Outcome::NotFound};
  const auto bytes = (*list)->read({game_.install, game_.oodle.get(), large_limits()}, *place);
  if (!bytes) return messages::Fault{question.id, word(bytes.error().kind)};
  const auto textures = open_textures(*bytes);
  if (!textures) return messages::Fault{question.id, word(textures.error().kind)};
  if (textures->empty()) return messages::Fault{question.id, Outcome::NotFound};
  const auto image = read_dds(textures->front().file);
  if (!image) return messages::Fault{question.id, word(image.error().kind)};
  if (image->width == 0 || image->height == 0) return messages::Fault{question.id, Outcome::Malformed};
  std::uint32_t level = 0;
  while (std::max(image->width, image->height) >> level > question.side) ++level;
  const auto tile = picture_tile(*image, level, 0, 0, question.side);
  if (!tile) return messages::Fault{question.id, word(tile.error().kind)};
  messages::SmallDrawn out{question.id, messages::side_at(image->width, level), messages::side_at(image->height, level),
                           tile->seen, {}};
  if (out.seen == 0) return out;
  const std::size_t wide = std::size_t{out.width} * 4;
  out.pixels.reserve(wide * out.height);
  for (std::size_t row = 0; row < out.height; ++row) {
    const auto from = tile->pixels.begin() + static_cast<std::ptrdiff_t>(row * question.side * 4);
    out.pixels.append(from, from + static_cast<std::ptrdiff_t>(wide));
  }
  return out;
}

messages::Answer Reader::reply(const messages::Pictured& question) {
  const auto list = icons();
  if (!list) return messages::Fault{question.id, list.error()};
  messages::PicturedFound out{question.id, {}};
  for (const std::uint32_t number : question.numbers) {
    if ((*list)->find_low(number) != nullptr) out.numbers.push_back(number);
  }
  return out;
}

messages::Answer Reader::reply(const messages::Models& question) {
  const auto list = characters();
  if (!list) return messages::Fault{question.id, list.error()};
  messages::ModelsFound out{question.id, static_cast<std::uint32_t>((*list)->size()), std::nullopt};
  if (!(*list)->empty()) out.first = (*list)->front();
  return out;
}

messages::Answer Reader::reply(const messages::Model& question) {
  const auto list = characters();
  if (!list) return messages::Fault{question.id, list.error()};
  messages::ModelFound out;
  out.id = question.id;
  const auto from = std::lower_bound((*list)->begin(), (*list)->end(), question.number);
  const auto to = std::upper_bound(from, (*list)->end(), question.number);
  if (from != (*list)->begin()) out.before = *std::prev(from);
  if (to != (*list)->end()) out.after = *to;
  if (from == to) return out;
  out.has = true;
  const auto read = model(question.number);
  if (!read) {
    out.why = read.error();
    return out;
  }
  if (const auto box = shape_box((*read)->model, std::nullopt)) {
    out.size = {millimetres(box->low.x, box->high.x), millimetres(box->low.y, box->high.y),
                millimetres(box->low.z, box->high.z)};
  }
  const dk::Model& found = (*read)->model;
  for (std::size_t i = 0; i < found.meshes.size(); ++i) {  // the reader's limits keep both counts within 32 bits
    const dk::Model::Mesh& mesh = found.meshes[i];
    const auto triangles = static_cast<std::uint32_t>(mesh.triangles.size() / 3);
    out.triangles += triangles;
    if (out.pieces.size() == messages::kMostPieces) {
      ++out.more;
      continue;
    }
    out.pieces.push_back({mesh.fault ? word(mesh.fault->kind) : Outcome::Ok,
                          static_cast<std::uint32_t>(mesh.corners.size()), triangles, (*read)->colours.of(i) != nullptr});
  }
  return out;
}

messages::Answer Reader::reply(const messages::View& question) {
  const auto read = model(question.number);
  if (!read) return messages::Fault{question.id, read.error()};
  OneModel& one = **read;
  if (question.piece && *question.piece >= one.model.meshes.size()) return messages::Fault{question.id, Outcome::NotFound};
  if (!one.picture || question.piece != one.from.piece || question.turn != one.from.turn || question.tilt != one.from.tilt) {
    one.picture.reset();  // its room first
    one.picture.emplace(one.model, question.piece, ModelEye{question.turn, question.tilt},
                        ModelLook{&one.normals, &one.colours});
    one.from = question;
  }
  const auto tile = one.picture->tile(messages::view_tiles(question.level), question.column, question.row,
                                      std::uint32_t{messages::kTileSide});
  if (!tile) return messages::Fault{question.id, word(tile.error().kind)};
  messages::ViewDrawn out{question.id, tile->seen, {}};
  if (out.seen != 0) out.pixels.assign(tile->pixels.begin(), tile->pixels.end());
  return out;
}

template <class Found, class Asked, class Answer>
messages::Answer Reader::of_talk(const Asked& question, Answer&& answer) {
  Found out;
  out.id = question.id;
  std::uint32_t number = question.talk;
  std::optional<MapId> map;
  if (number == 0) {
    map = map_of_block(question.map);
    const auto talk = talks_->standing.talk_of(files(), *map, question.entity, question.row);
    if (!talk) return messages::Fault{question.id, word(talk.error().kind)};
    if (!*talk) return out;
    if (**talk == 0) {
      out.of = messages::LinesFound::Of::Silent;
      return out;
    }
    number = **talk;
  }
  game_.install.keep_rows();  // the first look may ask for every map
  const auto script = talks_->scripts.script(files(), number, map);
  if (!script && script.error().kind == FaultKind::NotFound) return out;
  if (!script) return messages::Fault{question.id, word(script.error().kind)};
  return answer(**script, number);
}

messages::Answer Reader::reply(const messages::Lines& question) {
  return of_talk<messages::LinesFound>(question, [&](const Talk& talk, std::uint32_t number) -> messages::Answer {
    return lines_of(talk, number, question);
  });
}

messages::Answer Reader::reply(const messages::Choices& question) {
  return of_talk<messages::ChoicesFound>(question, [&](const Talk& talk, std::uint32_t number) -> messages::Answer {
    std::optional<Outcome> failed;  // to read the texts: rows without their words would look as if they had none
    auto found = choices_of(talk, number, question, [&](std::int32_t text) -> std::optional<std::string> {
      const auto menus = failed ? Unexpected{*failed} : texts(TextBinder::Menus);
      if (!menus) return failed = menus.error(), std::nullopt;
      return (*menus)->words(kChosenTables, text);
    });
    if (failed) return messages::Fault{question.id, *failed};
    return found;
  });
}

const std::map<std::uint32_t, std::vector<std::int64_t>>& Reader::named() {
  if (!talks_->named) {
    game_.install.keep_rows();
    const TalkNow leads = talk_leads();
    talks_->named.emplace();
    talks_->unread += talks_->scripts.each(files(), [&](std::uint32_t talk, const Talk& script) {
      talks_->named->emplace(talk, named_rows(script, leads).rows);
    });
  }
  return *talks_->named;
}

Reader::Read<const VoiceBanks*> Reader::banks() {
  if (!talks_->banks) {
    game_.install.keep_rows();  // each recording is looked for in several places
    auto read = VoiceBanks::open(game_.install);
    if (!read) return no(read.error());
    talks_->banks.emplace(std::move(*read));
  }
  return &*talks_->banks;
}

Reader::Read<const VoiceBanks*> Reader::named_banks() {
  const auto known = banks();
  if (!known || talks_->spoken) return known;
  const auto spoken = texts(TextBinder::Menus);
  if (!spoken) return Unexpected{spoken.error()};
  std::vector<std::int32_t> numbers, worded;
  for (const Table& t : (*spoken)->tables) {
    if (!is_spoken(t.number)) continue;
    t.table.each([&](std::int32_t n) {
      numbers.push_back(n);
      if (t.table.has(n) == TextTable::Has::Text) worded.push_back(n);
    });
  }
  static_cast<void>(talks_->banks->learn(worded));
  talks_->spoken.emplace(std::move(numbers));
  return known;
}

Reader::Read<VoicePeople*> Reader::people() {
  if (!talks_->people) {
    const auto known = named_banks();
    if (!known) return Unexpected{known.error()};
    std::vector<std::int32_t> numbers = *talks_->spoken;
    const auto more = numbered_voices(named(), [&](std::int32_t voice) { return (*known)->played(voice).has_value(); });
    numbers.insert(numbers.end(), more.begin(), more.end());
    auto found = VoicePeople::open(game_.install, **known, std::move(numbers));
    if (!found) return no(found.error());
    const std::vector<std::int32_t> voices = found->voices();
    const TalkingBodies all = talking_bodies(files());
    found->stand(all.bodies, talks_of_voices(named(), [&](std::int64_t row) { return numbered_line(row, voices); }));
    talks_->unread += all.unread;
    talks_->people.emplace(std::move(*found));
  }
  return &*talks_->people;
}

messages::Answer Reader::reply(const messages::Speakers& question) {
  static_assert(kVoicesOfOne == kTalksOfOne);
  const auto found = people();
  if (!found) return messages::Fault{question.id, found.error()};
  messages::SpeakersFound out;
  out.id = question.id, out.unread = talks_->unread;
  for (const VoiceBanks::Bank& b : talks_->banks->banks()) out.unread += b.why.has_value();
  const auto some = [&out](const auto& all) {
    out.more = out.more || all.size() > messages::kMostBodies;
    return std::vector(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(std::min(all.size(), messages::kMostBodies)));
  };
  for (const VoicePeople::Person& p : (*found)->people()) {
    if (out.speakers.size() == messages::kMostSpeakers || p.count > messages::kMostSayingsOfOne) {
      out.more = true;
      continue;
    }
    out.speakers.push_back({p.key, p.count, p.fitting, some(p.rows), some(p.talks)});
  }
  return out;
}

messages::Answer Reader::reply(const messages::Says& question) {
  const auto found = people();
  if (!found) return messages::Fault{question.id, found.error()};
  messages::SaysFound out;
  out.id = question.id, out.language = std::string(kLanguage);
  const VoicePeople::Person* const p = (*found)->find(question.key);
  if (p == nullptr || p->count > messages::kMostSayingsOfOne) return out;
  out.total = p->count;
  const auto spoken = texts(TextBinder::Menus);
  if (!spoken) return messages::Fault{question.id, spoken.error()};
  std::size_t bytes = 0;
  const auto theirs = (*found)->sayings(*p);
  for (std::size_t i = question.from; i < theirs.size() && out.sayings.size() < question.count; ++i) {
    const VoicePeople::Saying& s = theirs[i];
    std::string words = (*spoken)->words(kSpokenTables, s.voice).value_or("");
    std::vector<std::int32_t> rows = (*found)->rows_saying(s.voice);
    if (rows.size() > messages::kMostBodies) rows.clear();  // some of them would leave somebody out
    const std::size_t more = words.size() + rows.size() * 4;
    if (bytes + more > messages::kMostAnswered) break;
    bytes += more;
    const bool sure = s.sure && !words.empty();  // a voice whose text has another number has no words here
    out.sayings.push_back({s.voice, s.which, s.millis, sure, std::move(words), std::move(rows)});
  }
  return out;
}

messages::Answer Reader::reply(const messages::Sound& question) {
  messages::SoundFound out;
  out.id = question.id;
  auto known = banks();
  if (known && !(*known)->played(question.voice)) known = named_banks();  // the expansion's, asked for first of all
  if (!known) return messages::Fault{question.id, known.error()};
  const auto plays = (*known)->played(question.voice);
  if (!plays || question.which >= plays->size()) return out;
  const auto sound = one_sound(game_.install, **known, (*plays)[question.which]);
  if (!sound && sound.error().kind == FaultKind::NotFound) return out;
  if (!sound) return messages::Fault{question.id, word(sound.error().kind)};
  if (sound->rate > messages::kMostRate || sound->samples.size() > messages::kMostSamples) {
    return messages::Fault{question.id, Outcome::TooLarge};
  }
  out.rate = sound->rate, out.total = static_cast<std::uint32_t>(sound->samples.size());
  out.sound = some_of(sound->samples, question.from);
  return out;
}

messages::Answer Reader::reply(const messages::Silence& question) {
  using Where = messages::SilenceFound::Where;
  static_assert(kLongestSilence == messages::kMostMillis);
  const auto known = named_banks();  // with the longer numbers' names, whatever was asked before
  if (!known) return messages::Fault{question.id, known.error()};
  messages::SilenceFound out;
  out.id = question.id;
  for (const SilentVoice& v : silent_voices(**known, question.voice, messages::kMostSilent, *talks_->spoken)) {
    out.voices.push_back({v.voice, v.millis, v.own ? Where::Own : Where::Common});
  }
  return out;
}

messages::Answer Reader::reply(const messages::Words& question) {
  using Kind = messages::WordsFound::Kind;
  static_assert(kWordsOnEnd == messages::kLeastAlike);
  const auto begin = std::chrono::steady_clock::now();
  const auto ours = shipped_texts();
  OwnWords own;
  for (const ShippedText& t : ours) own.add(t.text);
  messages::WordsFound out;
  out.id = question.id;
  out.files = own.files(), out.words = static_cast<std::uint32_t>(own.words());
  for (const TextBinder binder : {TextBinder::Menus, TextBinder::Items}) {
    const auto read = texts(binder);
    if (!read) return messages::Fault{question.id, read.error()};
    if ((*read)->refused != 0) return messages::Fault{question.id, Outcome::Unsupported};
    for (const Table& t : (*read)->tables) {
      const std::uint64_t table = (std::uint64_t{static_cast<std::uint32_t>(t.number)} << 33) |
                                  (std::uint64_t{binder == TextBinder::Menus} << 32);
      t.table.each([&](std::int32_t number) {
        const auto text = t.table.text(number);
        if (!text || text->empty()) return;
        ++out.texts;
        own.compare(*text, table | static_cast<std::uint32_t>(number));
      });
    }
  }
  const std::vector<Stretch> all = own.stretches();
  for (const bool names : {false, true}) {
    for (const Stretch& s : all) {
      if (s.name != names) continue;
      ++(names ? out.names : out.lines);
      if (out.places.size() == messages::kMostAlike) continue;
      out.places.push_back({std::string(ours[s.file].name), s.line, s.place, s.words, s.texts,
                            s.name ? Kind::Name : s.whole ? Kind::Whole : Kind::Part});
    }
  }
  const auto took = std::chrono::steady_clock::now() - begin;
  out.millis = static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(took).count());
  return out;
}

messages::Answer Reader::answer(const messages::Question& question) {
  const messages::Fault failed{messages::id_of(question), Outcome::Failed};
  try {
    return std::visit(
        [&](const auto& q) -> messages::Answer {
          using Q = std::decay_t<decltype(q)>;
          constexpr bool others = std::is_same_v<Q, messages::Open> || std::is_same_v<Q, messages::NoGame> ||
                                  std::is_same_v<Q, messages::File> || std::is_same_v<Q, messages::FileSound>;
          if constexpr (others) return failed;
          else return reply(q);
        },
        question);
  } catch (...) {
    return failed;
  }
}

}  // namespace en::dk::child
