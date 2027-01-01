#ifdef _WIN32
#define EN_DK_API __declspec(dllexport)
#else
#define EN_DK_API __attribute__((visibility("default")))
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "counts.hpp"
#include "eldennet_devkit.h"
#include "en/dk/bnd4.hpp"
#include "en/dk/caves.hpp"
#include "en/dk/fights.hpp"
#include "en/dk/flag_asks.hpp"
#include "en/dk/flags.hpp"
#include "en/dk/game_files.hpp"
#include "en/dk/heights.hpp"
#include "en/dk/image_forms.hpp"
#include "en/dk/install.hpp"
#include "en/dk/land.hpp"
#include "en/dk/map_area.hpp"
#include "en/dk/map_tiles.hpp"
#include "en/dk/movements.hpp"
#include "en/dk/oodle.hpp"
#include "en/dk/paths.hpp"
#include "en/dk/pixels.hpp"
#include "en/dk/placement.hpp"
#include "en/dk/player_game.hpp"
#include "en/dk/plays.hpp"
#include "en/dk/script.hpp"
#include "en/dk/switches.hpp"
#include "en/dk/talk.hpp"
#include "en/dk/talk_flags.hpp"
#include "en/dk/text.hpp"
#include "en/dk/tile_mask.hpp"
#include "en/dk/turnings.hpp"

using namespace en::dk;

// The script with the events that every map's may start. The reader's views are into `bytes`.
struct SharedScript {
  std::vector<std::byte> bytes;
  std::optional<Script> script;
  std::int32_t answer = EN_DK_OK;
};

struct en_dk_game {
  std::shared_ptr<const Install> install;  // shared with each game that was opened again from this one
  std::filesystem::path folder;            // the executable's
  std::unique_ptr<Unpacker> oodle;         // none when the player's library can't be used
  std::optional<MapTiles> tiles;           // once one was asked for
  std::unique_ptr<const SharedScript> shared;  // likewise
};

namespace {

// No exception may cross into a caller written in another language.
template <class Do>
std::int32_t guarded(const Do& action) noexcept {
  try {
    return action();
  } catch (const std::bad_alloc&) {
    return EN_DK_NO_MEMORY;
  } catch (...) {
    return EN_DK_FAILED;
  }
}

std::int32_t open(const char* executable, en_dk_game** game, en_dk_about& about) {
  std::filesystem::path path;
  try {
    const std::string_view text(executable);
    path = std::u8string(text.begin(), text.end());
  } catch (const std::system_error&) {  // Windows: these bytes are no UTF-8
    return EN_DK_WRONG_CALL;
  }
  if (!path.is_absolute()) return EN_DK_WRONG_CALL;
  auto opened = open_player_game(path);
  if (!opened) return number_of(opened.error().kind);
  if (opened->version) {
    about.has_version = 1;
    std::copy(opened->version->begin(), opened->version->end(), std::begin(about.version));
  }
  about.archives = static_cast<std::uint32_t>(opened->install.archives());
  about.usable = static_cast<std::uint32_t>(opened->usable());
  about.oodle = static_cast<std::uint32_t>(opened->oodle_fault ? number_of(opened->oodle_fault->kind) : EN_DK_OK);
  opened->install.keep_rows();  // DataPiler asks for thousands of maps, most of which there are none of
  *game = new en_dk_game{std::make_shared<const Install>(std::move(opened->install)), path.parent_path(),
                         std::move(opened->oodle), std::nullopt, nullptr};
  return EN_DK_OK;
}

std::int32_t open_again(const en_dk_game& game, en_dk_game** again) {
  std::unique_ptr<Unpacker> oodle;
  if (game.oodle != nullptr) {
    auto loaded = load_oodle(game.folder);
    if (!loaded) return number_of(loaded.error().kind);
    oodle = std::move(*loaded);
  }
  *again = new en_dk_game{game.install, game.folder, std::move(oodle), std::nullopt, nullptr};
  return EN_DK_OK;
}

bool is_language(const char* language) noexcept {
  const std::string_view l(language);
  return l.size() == 5 && std::all_of(l.begin(), l.end(), [](char c) { return c >= 'a' && c <= 'z'; });
}

std::int32_t texts(const en_dk_game& game, const char* language, TextBinder binder, TextLayer layer,
                   en_dk_take_text take, void* context, en_dk_text_count& count) {
  const auto bytes = GameFiles(*game.install, game.oodle.get()).read(text_path(language, binder, layer));
  if (!bytes) return number_of(bytes.error().kind);
  const auto opened = open_binder(*bytes);
  if (!opened) return number_of(opened.error().kind);
  for (const Binder::File& f : opened->files()) {
    const auto refuse = [&count](FaultKind kind) {
      if (count.refused++ == 0) count.why = static_cast<std::uint32_t>(number_of(kind));
    };
    if (f.id < 0) {  // a table is known by its number alone
      refuse(FaultKind::Unsupported);
      continue;
    }
    const auto table = TextTable::open(f.bytes);
    if (!table) {
      refuse(table.error().kind);
      continue;
    }
    ++count.tables;
    bool stop = false;
    table->each([&](std::int32_t number) {
      if (stop) return;
      const auto text = table->text(number);
      ++count.numbers;
      count.texts += text ? 1 : 0;
      stop = take(context, static_cast<std::uint32_t>(f.id), number, text ? text->data() : nullptr,
                  text ? static_cast<std::uint32_t>(text->size()) : 0) != 0;
    });
    if (stop) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}

void copy(const Point& from, float (&to)[3]) noexcept { to[0] = from.x, to[1] = from.y, to[2] = from.z; }

std::int32_t places(const en_dk_game& game, std::uint32_t map, std::uint32_t types, en_dk_take_place take,
                    void* context, en_dk_place_count& count) {
  const auto two = [map](std::uint32_t unit) { return static_cast<std::uint8_t>(map / unit % 100); };
  const MapId id{two(1'000'000), two(10'000), two(100), two(1)};
  const auto bytes = GameFiles(*game.install, game.oodle.get()).read(placement_path(id));
  if (!bytes) return number_of(bytes.error().kind);
  count.version = placement_version(*bytes);
  auto placement = read_placement(*bytes);
  const bool unknown = !placement && placement.error().kind == FaultKind::Unsupported;
  if (unknown) {
    PlacementLimits any;
    any.any_version = true;
    placement = read_placement(*bytes, any);
    if (!placement) return EN_DK_UNSUPPORTED;
  }
  if (!placement) return number_of(placement.error().kind);
  count.parts = static_cast<std::uint32_t>(placement->parts.size());
  count.through = 1;
  count.models = static_cast<std::uint32_t>(placement->models.size());
  count.characters = placement->characters;
  count.models_amiss = placement->models_amiss, count.parts_amiss = placement->parts_amiss;
  count.strange = placement->strange;
  for (const Placement::Part& p : placement->parts) {
    if (p.type > 31 || (types >> p.type & 1) == 0) continue;
    en_dk_place out{};
    out.type = p.type;
    out.model = -1;
    if (p.model >= 0) {
      const auto number = character_number(placement->models[static_cast<std::size_t>(p.model)].name);
      if (number) out.model = *number;
    }
    out.entity = p.entity;
    if (p.character) {
      out.character = 1, out.row = p.character->row, out.talk = p.character->talk;
      count.odd += p.character->odd ? 1 : 0;
    }
    copy(p.position, out.position), copy(p.turn, out.turn);
    ++count.given;
    if (take(context, &out) != 0) return EN_DK_STOPPED;
  }
  return unknown ? EN_DK_UNSUPPORTED : EN_DK_OK;
}

std::int32_t masks(const en_dk_game& game, en_dk_take_mask take, void* context, en_dk_mask_count& count) {
  const auto bytes = GameFiles(*game.install, game.oodle.get()).read(kTileMasksPath);
  if (!bytes) return number_of(bytes.error().kind);
  const auto binder = open_binder(*bytes);
  if (!binder) return number_of(binder.error().kind);
  for (const Binder::File& f : binder->files()) {
    const auto sheet = mask_sheet(binder->name(f));
    if (!sheet) continue;
    const auto list = read_tile_masks(f.bytes);
    if (!list) {
      if (count.refused++ == 0) count.why = static_cast<std::uint32_t>(number_of(list.error().kind));
      continue;
    }
    ++count.sheets;
    for (const TileMask& m : list->tiles) {
      const en_dk_mask out{*sheet, m.level, m.column, m.row, m.exists ? 1u : 0u, m.pieces};
      ++count.given;
      if (take(context, &out) != 0) return EN_DK_STOPPED;
    }
  }
  return EN_DK_OK;
}

std::int32_t forms(const en_dk_game& game, PackKind kind, std::uint32_t most, en_dk_take_form take, void* context,
                   en_dk_form_count& count) {
  const auto read = image_forms(GameFiles(*game.install, game.oodle.get()), kind, most);
  if (!read) return number_of(read.error().kind);
  const auto why = [](const std::optional<Fault>& fault) {
    return static_cast<std::uint32_t>(fault ? number_of(fault->kind) : EN_DK_OK);
  };
  count = {read->largest, {},          read->packs,  read->numbers, read->others,       read->taken, read->unread,
           why(read->why), read->images, read->odd, why(read->odd_why), 0, 0};
  std::copy(read->places.begin(), read->places.end(), std::begin(count.places));
  for (const ImageForm& f : read->forms) {
    const en_dk_form out{static_cast<std::uint32_t>(f.format), f.code, f.width, f.height, f.levels, f.images};
    ++count.forms;
    if (take(context, &out) != 0) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}
static_assert(static_cast<int>(PixelFormat::Other) == EN_DK_FORM_OTHER && static_cast<int>(PixelFormat::Bc1) == 1 &&
              static_cast<int>(PixelFormat::Bc7) == 7 && static_cast<int>(PixelFormat::Rgba8) == EN_DK_FORM_RGBA8 &&
              static_cast<int>(PixelFormat::Bgra8) == EN_DK_FORM_BGRA8 &&
              static_cast<int>(PixelFormat::Bgr8) == EN_DK_FORM_BGR8 && kPackPlaces == 3);

std::int32_t tile(en_dk_game& game, const TileName& name, bool whole, std::uint32_t shrink, std::uint8_t* pixels,
                  std::uint32_t room, en_dk_picture& picture) {
  const GameFiles files(*game.install, game.oodle.get());
  if (!game.tiles) {
    auto tiles = MapTiles::open(files);
    if (!tiles) return number_of(tiles.error().kind);
    game.tiles.emplace(std::move(*tiles));
  }
  const auto read = game.tiles->read(files, name);
  if (!read) return number_of(read.error().kind);
  const Image& image = read->image;
  if (image.width % shrink != 0 || image.height % shrink != 0) return EN_DK_UNSUPPORTED;
  const std::uint64_t width = image.width / shrink, height = image.height / shrink, bytes = width * height * 4;
  if (bytes > 0xffff'ffff) return EN_DK_TOO_LARGE;
  picture = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), static_cast<std::uint32_t>(bytes),
             0};
  if (bytes > room) return EN_DK_TOO_LARGE;
  auto plain = to_rgba(image);
  if (!plain) return number_of(plain.error().kind);
  if (!whole) {
    const auto map = keep_map(name, image.width, image.height, *plain);
    if (!map) return number_of(map.error().kind);
  }
  plain = shrink_rgba(*plain, image.width, image.height, shrink);
  if (!plain) return number_of(plain.error().kind);
  std::copy(plain->begin(), plain->end(), pixels);
  for (std::size_t i = 3; i < plain->size(); i += 4) picture.seen += (*plain)[i] != 0 ? 1 : 0;
  return EN_DK_OK;
}

en_dk_pieces tally(const PieceTally& t) noexcept {
  return {t.maps,   t.maps_refused, t.pieces, t.pieces_refused, t.meshes_refused, t.placed, t.left_out,
          static_cast<std::uint32_t>(t.fault ? number_of(t.fault->kind) : EN_DK_OK)};
}

std::uint32_t metres(float wide) noexcept {
  return static_cast<std::uint32_t>(std::lround(std::clamp(wide, 0.0f, 1e9f)));
}

en_dk_cave numbers_of(const Cave& cave, std::uint64_t cells) noexcept {
  const CaveLayers::Found& f = cave.found;
  return {static_cast<std::uint32_t>(cells),
          cave.seeds,
          f.standing,
          f.on_top,
          f.other_way,
          f.against_the_clock ? 1u : 0u,
          static_cast<std::uint32_t>(f.layers),
          static_cast<std::uint32_t>(f.reached),
          cave.backdrops,
          cave.coarse,
          metres(cave.widest),
          metres(cave.narrowest_backdrop),
          cave.cut_short ? 1u : 0u,
          cave.turned,
          cave.tilted,
          tally(cave.pieces)};
}

std::string script_of(std::uint32_t map) {
  return map == EN_DK_NO_MAP ? std::string(kCommonScriptPath) : script_path(map_of(map));
}

std::int32_t there(const en_dk_game& game, std::uint32_t what, std::span<const std::uint32_t> maps, std::uint8_t* out) {
  for (const std::uint32_t map : maps) {
    if (map >= 100'000'000 && !(map == EN_DK_NO_MAP && what == EN_DK_SCRIPTS)) return EN_DK_WRONG_CALL;
  }
  for (const std::uint32_t map : maps) {
    const auto entry = game.install->find(what == EN_DK_SCRIPTS ? script_of(map)
                                          : what == EN_DK_TALKS ? talks_path(map_of(map))
                                                                : placement_path(map_of(map)));
    *out++ = entry || entry.error().kind != FaultKind::NotFound ? 1 : 0;
  }
  return EN_DK_OK;
}

std::int32_t heights(const en_dk_game& game, std::uint32_t sheet, std::uint32_t level, std::span<const en_dk_put> puts,
                     std::int16_t* samples, std::uint32_t room, std::uint8_t* whose, en_dk_tile_ground* tiles,
                     en_dk_cave* floors, en_dk_land& out) {
  out.side = SheetHeights::side(level);
  out.bytes = out.side * out.side * static_cast<std::uint32_t>(sizeof(std::int16_t));
  const auto place = sheet_place(sheet);
  if (!place) return EN_DK_UNSUPPORTED;
  out.area = place->area;
  out.west = static_cast<std::int32_t>(place->west);
  out.north = static_cast<std::int32_t>(place->north);
  if (room < out.bytes) return EN_DK_TOO_LARGE;
  const GameFiles files(*game.install, game.oodle.get());
  const bool under = sheet == 1 && !puts.empty();
  auto land = under ? en::proto::Expected<Land, Fault>(*bare_land(sheet)) : read_land(files, sheet);
  if (!land) return number_of(land.error().kind);
  std::vector<MapPut> maps;
  for (const en_dk_put& p : puts) maps.push_back({map_of(p.map), p.x, p.y, p.z});
  const auto grounds = put_maps(files, *land, maps);
  if (!grounds) return EN_DK_STOPPED;
  if (floors != nullptr) {
    for (const MapGround& g : *grounds) {
      *floors = numbers_of(g.cave, g.cells);
      if (g.fault) floors->pieces.why = static_cast<std::uint32_t>(number_of(g.fault->kind));
      ++floors;
    }
  }
  const GroundTally tallied = count_ground(*land);
  out.from_squares = static_cast<std::uint32_t>(tallied.squares);
  out.from_afar = static_cast<std::uint32_t>(tallied.afar);
  out.from_maps = static_cast<std::uint32_t>(tallied.maps);
  out.slabs = land->slabs.pieces;
  out.slab_samples = static_cast<std::uint32_t>(land->slabs.samples);
  out.specks = land->specks;
  out.marks = land->marks;
  out.cut_short = land->cut_short ? 1 : 0;
  out.squares = tally(land->squares);
  out.afar = tally(land->afar);
  const Evened evened = land->heights.even_out();
  out.filled = static_cast<std::uint32_t>(evened.filled);
  out.sloped = static_cast<std::uint32_t>(evened.sloped);
  for (std::uint32_t row = 0; row < out.side; ++row) {
    for (std::uint32_t column = 0; column < out.side; ++column) {
      *samples++ = land->heights.sample(level, column, row);
      if (whose != nullptr) {
        *whose++ = static_cast<std::uint8_t>(land->of[(std::size_t{row} * SheetHeights::kSide + column) << level]);
      }
    }
  }
  if (tiles != nullptr) {
    for (const TileGround& t : tallied.tiles) *tiles++ = {t.squares, t.afar, t.maps, t.none};
  }
  return EN_DK_OK;
}

std::int32_t cave_floor(const en_dk_game& game, MapId map, en_dk_cell* cells, std::uint32_t room, en_dk_cave& out) {
  const GameFiles files(*game.install, game.oodle.get());
  const auto cave = read_cave(files, map, {});
  if (!cave) return number_of(cave.error().kind);
  out = numbers_of(*cave, cave->found.floor.cells.size());
  if (room < out.cells) return EN_DK_TOO_LARGE;
  for (const CaveFloor::Cell& c : cave->found.floor.cells) *cells++ = {c.row, c.column, c.height};
  return EN_DK_OK;
}

std::unique_ptr<const SharedScript> open_shared(const GameFiles& files) {
  auto out = std::make_unique<SharedScript>();
  auto bytes = files.read(kSharedScriptPath);
  if (!bytes) {
    out->answer = number_of(bytes.error().kind);
    return out;
  }
  out->bytes = std::move(*bytes);
  auto script = Script::open(out->bytes);
  if (script) {
    out->script = std::move(*script);
  } else {
    out->answer = number_of(script.error().kind);
  }
  return out;
}

// Opens the script of a map, and the one with the events that every map shares, and lets `find` go through them. What is
// told of every script goes into `count`; `find` answers what it handed over, and what going through the events came to.
template <class Count, class Find>
std::int32_t with_script(en_dk_game& game, std::uint32_t map, Count& count, const Find& find) {
  const GameFiles files(*game.install, game.oodle.get());
  const auto bytes = files.read(script_of(map));
  if (!bytes) return number_of(bytes.error().kind);
  const auto script = Script::open(*bytes);
  if (!script) {
    const auto header = script_header(*bytes);
    std::transform(header.begin(), header.end(), std::begin(count.header),
                   [](std::uint64_t n) { return static_cast<std::uint32_t>(std::min<std::uint64_t>(n, 0xffff'ffff)); });
    return number_of(script.error().kind);
  }
  if (!game.shared) game.shared = open_shared(files);
  count.version = script->version();
  count.events = static_cast<std::uint32_t>(script->events().size());
  count.steps = static_cast<std::uint32_t>(script->steps().size());
  count.amiss = script->amiss();
  count.shared = static_cast<std::uint32_t>(game.shared->answer);
  const Script* const shared = game.shared->script ? &*game.shared->script : nullptr;
  if (shared != nullptr) count.shared_amiss = shared->amiss();
  const auto walked = [&count](const Walked& w) {
    count.runs = w.runs, count.lost = w.lost, count.short_of = w.short_of, count.odd = w.odd;
    count.cut_short = w.cut_short ? 1 : 0;
  };
  return find(*script, shared, walked);
}

std::int32_t fights(en_dk_game& game, std::uint32_t map, en_dk_take_fight take, void* context,
                    en_dk_fight_count& count) {
  return with_script(game, map, count, [&](const Script& script, const Script* shared, const auto& walked) {
    const Fights read = read_fights(script, shared);
    walked(read);
    count.nameless = read.nameless, count.hidden = read.hidden, count.falls = read.falls;
    for (const Fight& f : read.fights) {
      const std::uint32_t what = f.what == Fight::What::Bar ? EN_DK_FIGHT_BAR : EN_DK_FIGHT_FALL;
      const en_dk_fight out{what, f.kind, f.event, f.entity, f.number, f.after ? 1u : 0u};
      ++count.given;
      if (take(context, &out) != 0) return EN_DK_STOPPED;
    }
    return EN_DK_OK;
  });
}

std::uint32_t number_of(FlagPlace::How how) {
  return how == FlagPlace::How::Alone ? EN_DK_FLAG_ALONE : how == FlagPlace::How::Range ? EN_DK_FLAG_RANGE : EN_DK_FLAG_ONE_OF_RANGE;
}

std::int32_t flags(en_dk_game& game, std::uint32_t map, std::span<const std::uint32_t> wanted, en_dk_take_flag take,
                   void* context, en_dk_flag_count& count) {
  return with_script(game, map, count, [&](const Script& script, const Script* shared, const auto& walked) {
    const FlagPlaces read = find_flag_places(script, shared, wanted);
    walked(read);
    count.alone = read.alone, count.ranges = read.ranges, count.odd_ranges = read.odd_ranges, count.own = read.own;
    for (const FlagPlace& f : read.places) {
      const en_dk_flag out{f.flag, f.event, f.sets ? 1u : 0u, number_of(f.how), f.kind, f.first, f.last};
      ++count.given;
      if (take(context, &out) != 0) return EN_DK_STOPPED;
    }
    return EN_DK_OK;
  });
}

// Hands over the characters of a map whose row is one of `rows`, with the groups they belong to.
std::int32_t bodies(const en_dk_game& game, std::uint32_t map, std::span<const std::int32_t> rows, en_dk_take_body take,
                    void* context, en_dk_body_count& count) {
  const auto bytes = GameFiles(*game.install, game.oodle.get()).read(placement_path(map_of(map)));
  if (!bytes) return number_of(bytes.error().kind);
  count.version = placement_version(*bytes);
  const auto placement = read_placement(*bytes);
  if (!placement) return number_of(placement.error().kind);
  const std::set<std::int32_t> wanted(rows.begin(), rows.end());
  for (const Placement::Part& p : placement->parts) {
    if (!p.character) continue;
    ++count.characters;
    count.cramped += p.character->cramped ? 1 : 0;
    const auto& groups = p.character->groups;
    count.grouped += std::any_of(groups.begin(), groups.end(), [](std::uint32_t g) { return g != 0; }) ? 1 : 0;
    if (!wanted.contains(p.character->row)) continue;
    en_dk_body out{p.entity, p.character->row, p.type, {}};
    static_assert(sizeof out.groups == sizeof groups);
    std::copy(groups.begin(), groups.end(), std::begin(out.groups));
    ++count.given;
    if (take(context, &out) != 0) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}

void followed(const Followed& read, en_dk_switch_count& count) {
  count.switches = read.steps, count.unreached = read.unreached, count.jumps = read.jumps;
  count.lost_jumps = read.lost_jumps, count.passed_over = read.passed_over;
}

std::int32_t switches(en_dk_game& game, std::uint32_t map, std::span<const std::uint32_t> wanted,
                      en_dk_take_switch take, void* context, en_dk_switch_count& count) {
  return with_script(game, map, count, [&](const Script& script, const Script* shared, const auto& walked) {
    const BodySwitches read = find_switches(script, shared, wanted, {.max_asks = EN_DK_ASKS_MOST});
    walked(read), followed(read, count);
    for (const BodySwitch& s : read.switches) {
      en_dk_switch out{s.body, s.event, s.on ? 1u : 0u, static_cast<std::uint32_t>(s.after), 0, s.ways, {}, {}, {}};
      out.asks = s.too_many ? std::uint32_t{EN_DK_ASKS_MOST} + 1 : static_cast<std::uint32_t>(s.asks.size());
      for (std::size_t i = 0; i < s.asks.size(); ++i) {
        out.flags[i] = s.asks[i].flag, out.set[i] = s.asks[i].set, out.clear[i] = s.asks[i].clear;
      }
      ++count.given;
      if (take(context, &out) != 0) return EN_DK_STOPPED;
    }
    return EN_DK_OK;
  });
}
static_assert(static_cast<int>(After::Something) == EN_DK_AFTER_SOMETHING);

std::int32_t movements(const en_dk_game& game, std::uint32_t character, std::span<const std::uint32_t> wanted,
                       en_dk_take_movement take, void* context, en_dk_movement_count& count) {
  const auto read = find_movements(GameFiles(*game.install, game.oodle.get()), static_cast<std::uint16_t>(character), wanted);
  if (!read) return number_of(read.error().kind);
  count = {read->binders, read->split, read->by_set, read->unread, EN_DK_OK, read->files, read->agree, read->tables,
           read->tables_amiss, static_cast<std::uint32_t>(std::min<std::uint64_t>(read->entries, 0xffff'ffff)),
           read->looked, read->silent};
  if (read->why) count.why = static_cast<std::uint32_t>(number_of(read->why->kind));
  for (const Movement& m : read->found) {
    const en_dk_movement out{m.number, m.file ? 1u : 0u, static_cast<std::uint32_t>(m.entry), m.lasts.value_or(0),
                             m.by_other ? 1u : 0u};
    if (take(context, &out) != 0) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}
static_assert(static_cast<int>(Movement::Entry::Unclear) == EN_DK_ENTRY_UNCLEAR);

std::int32_t turnings(const en_dk_game& game, std::uint32_t character, std::span<const std::uint32_t> wanted,
                      en_dk_take_turning take, void* context, en_dk_turning_count& count) {
  const auto read = find_turnings(GameFiles(*game.install, game.oodle.get()), static_cast<std::uint16_t>(character), wanted);
  if (!read) return number_of(read.error().kind);
  count = {read->binders, read->unread, EN_DK_OK, read->files, read->other, read->still, read->unclear, read->read,
           read->again, read->agree, read->turned, {}, {}};
  if (read->why) count.why = static_cast<std::uint32_t>(number_of(read->why->kind));
  std::copy(read->steps[0].begin(), read->steps[0].end(), count.to_one);
  std::copy(read->steps[1].begin(), read->steps[1].end(), count.to_other);
  const auto whole = [](double v) { return static_cast<std::int32_t>(std::clamp(std::round(v), -2e9, 2e9)); };
  for (const Turning& t : read->found) {
    const en_dk_turning out{t.number, t.named ? 1u : 0u, static_cast<std::uint32_t>(t.way.says), whole(t.way.turned * 10),
                            static_cast<std::uint32_t>(whole(t.way.moved * 1000)), t.way.lasts};
    if (take(context, &out) != 0) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}
static_assert(static_cast<int>(MovementWay::Says::Other) == EN_DK_WAY_OTHER);

std::int32_t plays(en_dk_game& game, std::uint32_t map, std::span<const std::uint32_t> wanted,
                   std::span<const std::uint32_t> movements, en_dk_take_play take, void* context,
                   en_dk_play_count& count) {
  return with_script(game, map, count, [&](const Script& script, const Script* shared, const auto& walked) {
    const BodyPlays read = find_plays(script, shared, wanted, movements);
    walked(read);
    count.played = read.played, count.turned = read.turned, count.named = read.named;
    for (const BodyPlay& p : read.plays) {
      const en_dk_play out{p.body, p.event, p.bank, p.kind, p.movement, p.target};
      ++count.given;
      if (take(context, &out) != 0) return EN_DK_STOPPED;
    }
    return EN_DK_OK;
  });
}

// Hands over a step with the flags asked before it: a record for each, or one alone. `out` holds what they share.
template <class Record, class Give>
bool give_asks(Record out, bool too_many, const std::vector<FlagAsk>& asks, const Give& give) {
  out.asks = too_many ? std::uint32_t{EN_DK_ASKS_MORE} : static_cast<std::uint32_t>(asks.size());
  if (asks.empty()) return give(out);
  return std::all_of(asks.begin(), asks.end(), [&](const FlagAsk& a) {
    out.ask = a.flag, out.set = a.set, out.clear = a.clear;
    return give(out);
  });
}

std::int32_t sets(en_dk_game& game, std::uint32_t map, std::span<const std::uint32_t> wanted, en_dk_take_set take,
                  void* context, en_dk_switch_count& count) {
  return with_script(game, map, count, [&](const Script& script, const Script* shared, const auto& walked) {
    const FlagSets read = find_flag_sets(script, shared, wanted, {.max_asks = EN_DK_ASKS_MOST});
    walked(read), followed(read, count);
    const auto give = [&](const en_dk_set& out) {
      ++count.given;
      return take(context, &out) == 0;
    };
    std::uint32_t turn = 0;
    for (const FlagSet& s : read.sets) {
      const en_dk_set out{++turn,  s.flag, s.event, s.on ? 1u : 0u, number_of(s.how), static_cast<std::uint32_t>(s.after),
                          s.ways, 0,      0,       0,              0};
      if (!give_asks(out, s.too_many, s.asks, give)) return EN_DK_STOPPED;
    }
    return EN_DK_OK;
  });
}

// What was counted of one map's talks by some name of it, the most often first; as many as there is room for.
template <class Key, std::size_t N, class Say>
void most_often(const std::map<Key, std::uint32_t>& of, std::uint32_t (&out)[N], std::size_t each, const Say& say) {
  std::vector<std::pair<std::uint32_t, Key>> all;
  for (const auto& [key, times] : of) all.emplace_back(times, key);
  std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  for (std::size_t i = 0; i < all.size() && (i + 1) * each <= N; ++i) {
    say(all[i].second, out + i * each);
    out[i * each + each - 1] = all[i].first;
  }
}

void count_talk(const TalkSteps& read, en_dk_talk_count& count) {
  count.begun += read.begun, count.states += read.states, count.unreached += read.unreached;
  count.calls += read.calls, count.lost += read.lost, count.words += read.words, count.odd += read.odd;
  count.sets += read.sets, count.unsettled += read.unsettled, count.elsewhere += read.elsewhere;
  count.cut_short += read.cut_short ? 1 : 0;
}

// Opens one map's talks, tells each that could be read by its number, and lets `find` go through it. `find` gives nullopt
// when it was told to stop, else what going through the talk came to; none for one it didn't look at.
template <class Give, class Find>
std::int32_t with_talks(const en_dk_game& game, std::uint32_t map, en_dk_talk_count& count, const Give& give,
                        const Find& find) {
  const GameFiles files(*game.install, game.oodle.get());
  const auto bytes = files.read(talks_path(map_of(map)));
  if (!bytes) return number_of(bytes.error().kind);
  const auto binder = open_binder(*bytes);
  if (!binder) return number_of(binder.error().kind);
  TalkSteps of_all;
  for (const Binder::File& f : binder->files()) {
    ++count.files;
    const auto number = talk_number(binder->name(f));
    if (!number) continue;
    const auto differs = [&](const Talk* read) {
      if (count.head[0] != 0) return;
      const auto head = talk_head(f.bytes);
      std::copy_n(head.begin(), std::min(head.size(), std::size(count.head)), std::begin(count.head));
      if (read == nullptr) return;
      const std::array came = {read->machines().size(), read->states().size(),  read->branches().size(),
                               read->calls().size(),    read->numbers().size(), read->ways_on().size()};
      static_assert(sizeof count.came_to / sizeof count.came_to[0] == std::tuple_size_v<decltype(came)>);
      std::transform(came.begin(), came.end(), std::begin(count.came_to),
                     [](std::size_t n) { return static_cast<std::uint32_t>(n); });
    };
    const auto talk = Talk::open(f.bytes);
    if (!talk) {
      if (count.unread++ == 0) count.why = static_cast<std::uint32_t>(number_of(talk.error().kind));
      differs(nullptr);
      continue;
    }
    if (talk->amiss() != 0) ++count.amiss, differs(&*talk);
    for (std::size_t k = 0; k < std::size(count.differs); ++k) count.differs[k] += talk->differs() >> k & 1;
    ++count.talks;
    if (!give(*number)) return EN_DK_STOPPED;
    const bool whole = find(*number, *talk, [&](const TalkSteps& read) {
      count_talk(read, count);
      for (const auto& [what, times] : read.takers) of_all.takers[what] += times;
      for (const auto& [byte, times] : read.odd_at) of_all.odd_at[byte] += times;
      most_often(of_all.takers, count.takers, 3, [](const auto& what, std::uint32_t* to) {
        to[0] = static_cast<std::uint32_t>(what.first), to[1] = static_cast<std::uint32_t>(what.second);
      });
      most_often(of_all.odd_at, count.odd_at, 2, [](std::uint8_t byte, std::uint32_t* to) { to[0] = byte; });
    });
    if (!whole) return EN_DK_STOPPED;
  }
  return EN_DK_OK;
}

std::int32_t talks(const en_dk_game& game, std::uint32_t map, std::span<const std::uint32_t> wanted, bool besides,
                   en_dk_take_talk take, void* context, en_dk_talk_count& count) {
  const auto give = [&](const en_dk_talk& out) {
    ++count.given;
    return take(context, &out) == 0;
  };
  const auto name = [&](std::uint32_t talk) { return give({talk, 0, 0, 0, 0, 0, 0, 0, 0}); };
  return with_talks(game, map, count, name, [&](std::uint32_t number, const Talk& talk, const auto& went) {
    const TalkSteps read = find_talk_steps(talk, wanted, {.max_asks = EN_DK_ASKS_MOST, .wanted_besides = besides});
    went(read);
    std::uint32_t turn = 0;
    return std::all_of(read.steps.begin(), read.steps.end(), [&](const TalkStep& s) {
      const en_dk_talk out{number, ++turn, s.flag, s.on ? 1u : 0u, s.ways, 0, 0, 0, 0};
      return give_asks(out, s.too_many, s.asks, give);
    });
  });
}

std::int32_t talk_flags(const en_dk_game& game, std::uint32_t map, std::span<const std::uint32_t> wanted,
                        en_dk_take_talk_flag take, void* context, en_dk_talk_count& count) {
  const auto give = [&](const en_dk_talk_flag& out) {
    ++count.given;
    return take(context, &out) == 0;
  };
  const auto name = [&](std::uint32_t talk) { return give({talk, 0, 0, 0}); };
  return with_talks(game, map, count, name, [&](std::uint32_t number, const Talk& talk, const auto& went) {
    if (std::find(wanted.begin(), wanted.end(), number) == wanted.end()) return true;
    const TalkFlags read = list_talk_flags(talk, {.max_steps = EN_DK_TALK_FLAGS_MOST});
    went(read.read);
    std::uint32_t turn = 0;
    return std::all_of(read.flags.begin(), read.flags.end(), [&](const TalkFlag& f) {
      return give({number, ++turn, f.flag, static_cast<std::uint32_t>(f.does) + EN_DK_TALK_SETS});
    });
  });
}
static_assert(static_cast<int>(TalkFlag::Does::Counts) + EN_DK_TALK_SETS == EN_DK_TALK_COUNTS);

}  // namespace

extern "C" {

std::uint32_t en_dk_abi(void) { return EN_DK_ABI; }

const char* en_dk_label(void) { return EN_DK_VERSION; }

std::int32_t en_dk_open(const char* executable, en_dk_game** game, en_dk_about* about) {
  if (game != nullptr) *game = nullptr;
  en_dk_about seen{};
  const std::int32_t answer = executable == nullptr || game == nullptr
                                  ? EN_DK_WRONG_CALL
                                  : guarded([&] { return open(executable, game, seen); });
  if (about != nullptr) *about = seen;
  return answer;
}

std::int32_t en_dk_open_again(en_dk_game* game, en_dk_game** again) {
  if (again != nullptr) *again = nullptr;
  if (game == nullptr || again == nullptr) return EN_DK_WRONG_CALL;
  return guarded([&] { return open_again(*game, again); });
}

std::int32_t en_dk_keep(void* room, const void* record) {
  auto* const r = static_cast<en_dk_room*>(room);
  if (r == nullptr || record == nullptr || r->record == 0) return 1;
  if (r->at != nullptr && r->used <= r->bytes && r->bytes - r->used >= r->record) {
    std::memcpy(static_cast<std::byte*>(r->at) + r->used, record, r->record);
  }
  r->used += r->record;
  return 0;
}

void en_dk_close(en_dk_game* game) { delete game; }

std::int32_t en_dk_text(en_dk_game* game, const char* language, std::uint32_t binder, std::uint32_t layer,
                        en_dk_take_text take, void* context, en_dk_text_count* count) {
  en_dk_text_count seen{};
  const bool right = game != nullptr && language != nullptr && is_language(language) && binder <= EN_DK_MENUS &&
                     layer <= EN_DK_SECOND && take != nullptr;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return texts(*game, language, binder == EN_DK_ITEMS ? TextBinder::Items : TextBinder::Menus,
                 layer == EN_DK_BASE    ? TextLayer::Base
                 : layer == EN_DK_FIRST ? TextLayer::First
                                        : TextLayer::Second,
                 take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_places(en_dk_game* game, std::uint32_t map, std::uint32_t types, en_dk_take_place take,
                          void* context, en_dk_place_count* count) {
  en_dk_place_count seen{};
  const bool right = game != nullptr && map < 100'000'000 && types != 0 && take != nullptr;
  const std::int32_t answer =
      !right ? EN_DK_WRONG_CALL : guarded([&] { return places(*game, map, types, take, context, seen); });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_masks(en_dk_game* game, en_dk_take_mask take, void* context, en_dk_mask_count* count) {
  en_dk_mask_count seen{};
  const std::int32_t answer = game == nullptr || take == nullptr
                                  ? EN_DK_WRONG_CALL
                                  : guarded([&] { return masks(*game, take, context, seen); });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_forms(en_dk_game* game, std::uint32_t kind, std::uint32_t most, en_dk_take_form take, void* context,
                         en_dk_form_count* count) {
  en_dk_form_count seen{};
  const bool right =
      game != nullptr && kind <= EN_DK_CHARACTERS && most >= 1 && most <= EN_DK_PACKS_MOST && take != nullptr;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return forms(*game, kind == EN_DK_ICONS ? PackKind::Icons : PackKind::Characters, most, take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_tile(en_dk_game* game, std::uint32_t sheet, std::uint32_t level, std::uint32_t column,
                        std::uint32_t row, std::uint32_t pieces, std::uint32_t what, std::uint32_t shrink,
                        std::uint8_t* pixels, std::uint32_t room, en_dk_picture* picture) {
  en_dk_picture seen{};
  const bool right = game != nullptr && sheet <= 99 && level <= 9 && column <= 99 && row <= 99 &&
                     what <= EN_DK_TILE_WHOLE && (shrink == 1 || shrink == 2 || shrink == 4 || shrink == 8) &&
                     (pixels != nullptr || room == 0);
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    const TileName name{static_cast<std::uint8_t>(sheet), static_cast<std::uint8_t>(level),
                        static_cast<std::uint8_t>(column), static_cast<std::uint8_t>(row), pieces};
    return tile(*game, name, what == EN_DK_TILE_WHOLE, shrink, pixels, room, seen);
  });
  if (picture != nullptr) *picture = seen;
  return answer;
}

std::int32_t en_dk_heights(en_dk_game* game, std::uint32_t sheet, std::uint32_t level, const en_dk_put* puts,
                           std::uint32_t put_count, std::int16_t* samples, std::uint32_t room, std::uint8_t* whose,
                           en_dk_tile_ground* tiles, en_dk_cave* floors, en_dk_land* land) {
  en_dk_land seen{};
  const bool listed = put_count <= EN_DK_PUTS_MAX && (puts != nullptr || put_count == 0);
  const std::span<const en_dk_put> maps(puts, listed ? put_count : 0);
  const auto sane = [](double metres) { return std::abs(metres) < 1e6; };  // no for what is no number
  const bool right = game != nullptr && sheet <= 99 && level < kHeightLevels && listed &&
                     (samples != nullptr || room == 0) &&
                     std::all_of(maps.begin(), maps.end(), [&](const en_dk_put& p) {
                       return p.map < 100'000'000 && sane(p.x) && sane(p.y) && sane(p.z);
                     });
  const std::int32_t answer =
      !right ? EN_DK_WRONG_CALL
             : guarded([&] { return heights(*game, sheet, level, maps, samples, room, whose, tiles, floors, seen); });
  if (land != nullptr) *land = seen;
  return answer;
}

std::int32_t en_dk_cave_floor(en_dk_game* game, std::uint32_t map, en_dk_cell* cells, std::uint32_t room,
                              en_dk_cave* cave) {
  en_dk_cave seen{};
  const bool right = game != nullptr && map < 100'000'000 && (cells != nullptr || room == 0);
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return cave_floor(*game, map_of(map), cells, room, seen);
  });
  if (cave != nullptr) *cave = seen;
  return answer;
}

std::int32_t en_dk_there(en_dk_game* game, std::uint32_t what, const std::uint32_t* maps, std::uint32_t map_count,
                         std::uint8_t* out) {
  const bool right =
      game != nullptr && what <= EN_DK_TALKS && maps != nullptr && out != nullptr && map_count <= EN_DK_MAPS_MOST;
  return !right ? EN_DK_WRONG_CALL : guarded([&] { return there(*game, what, std::span(maps, map_count), out); });
}

std::int32_t en_dk_fights(en_dk_game* game, std::uint32_t map, en_dk_take_fight take, void* context,
                          en_dk_fight_count* count) {
  en_dk_fight_count seen{};
  const bool right = game != nullptr && (map < 100'000'000 || map == EN_DK_NO_MAP) && take != nullptr;
  const std::int32_t answer =
      !right ? EN_DK_WRONG_CALL : guarded([&] { return fights(*game, map, take, context, seen); });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_flags(en_dk_game* game, std::uint32_t map, const std::uint32_t* wanted, std::uint32_t wanted_count,
                         en_dk_take_flag take, void* context, en_dk_flag_count* count) {
  en_dk_flag_count seen{};
  const bool right = game != nullptr && (map < 100'000'000 || map == EN_DK_NO_MAP) && take != nullptr &&
                     wanted != nullptr && wanted_count > 0 && wanted_count <= EN_DK_FLAGS_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return flags(*game, map, std::span(wanted, wanted_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_bodies(en_dk_game* game, std::uint32_t map, const std::int32_t* rows, std::uint32_t row_count,
                          en_dk_take_body take, void* context, en_dk_body_count* count) {
  en_dk_body_count seen{};
  const bool right = game != nullptr && map < 100'000'000 && take != nullptr && rows != nullptr && row_count > 0 &&
                     row_count <= EN_DK_ROWS_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return bodies(*game, map, std::span(rows, row_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_switches(en_dk_game* game, std::uint32_t map, const std::uint32_t* wanted,
                            std::uint32_t wanted_count, en_dk_take_switch take, void* context,
                            en_dk_switch_count* count) {
  en_dk_switch_count seen{};
  const bool right = game != nullptr && (map < 100'000'000 || map == EN_DK_NO_MAP) && take != nullptr &&
                     wanted != nullptr && wanted_count > 0 && wanted_count <= EN_DK_BODIES_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return switches(*game, map, std::span(wanted, wanted_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_movements(en_dk_game* game, std::uint32_t character, const std::uint32_t* wanted,
                             std::uint32_t wanted_count, en_dk_take_movement take, void* context,
                             en_dk_movement_count* count) {
  en_dk_movement_count seen{};
  const bool right = game != nullptr && character < 10'000 && take != nullptr && wanted != nullptr && wanted_count > 0 &&
                     wanted_count <= EN_DK_MOVEMENTS_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return movements(*game, character, std::span(wanted, wanted_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_turnings(en_dk_game* game, std::uint32_t character, const std::uint32_t* wanted,
                            std::uint32_t wanted_count, en_dk_take_turning take, void* context,
                            en_dk_turning_count* count) {
  en_dk_turning_count seen{};
  const bool right = game != nullptr && character < 10'000 && take != nullptr && (wanted != nullptr || wanted_count == 0) &&
                     wanted_count <= EN_DK_MOVEMENTS_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return turnings(*game, character, std::span(wanted, wanted_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_plays(en_dk_game* game, std::uint32_t map, const std::uint32_t* wanted, std::uint32_t wanted_count,
                         const std::uint32_t* movements, std::uint32_t movement_count, en_dk_take_play take, void* context,
                         en_dk_play_count* count) {
  en_dk_play_count seen{};
  const bool right = game != nullptr && (map < 100'000'000 || map == EN_DK_NO_MAP) && take != nullptr &&
                     wanted != nullptr && wanted_count > 0 && wanted_count <= EN_DK_BODIES_MOST && movements != nullptr &&
                     movement_count > 0 && movement_count <= EN_DK_MOVEMENTS_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return plays(*game, map, std::span(wanted, wanted_count), std::span(movements, movement_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_sets(en_dk_game* game, std::uint32_t map, const std::uint32_t* wanted, std::uint32_t wanted_count,
                        en_dk_take_set take, void* context, en_dk_switch_count* count) {
  en_dk_switch_count seen{};
  const bool right = game != nullptr && (map < 100'000'000 || map == EN_DK_NO_MAP) && take != nullptr &&
                     wanted != nullptr && wanted_count > 0 && wanted_count <= EN_DK_FLAGS_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return sets(*game, map, std::span(wanted, wanted_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_talks(en_dk_game* game, std::uint32_t map, const std::uint32_t* wanted, std::uint32_t wanted_count,
                         std::uint32_t besides, en_dk_take_talk take, void* context, en_dk_talk_count* count) {
  en_dk_talk_count seen{};
  const bool right = game != nullptr && map < 100'000'000 && take != nullptr && wanted != nullptr && wanted_count > 0 &&
                     wanted_count <= EN_DK_FLAGS_MOST && besides <= 1;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return talks(*game, map, std::span(wanted, wanted_count), besides == 1, take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_talk_flags(en_dk_game* game, std::uint32_t map, const std::uint32_t* wanted,
                              std::uint32_t wanted_count, en_dk_take_talk_flag take, void* context,
                              en_dk_talk_count* count) {
  en_dk_talk_count seen{};
  const bool right = game != nullptr && map < 100'000'000 && take != nullptr && wanted != nullptr && wanted_count > 0 &&
                     wanted_count <= EN_DK_TALKS_MOST;
  const std::int32_t answer = !right ? EN_DK_WRONG_CALL : guarded([&] {
    return talk_flags(*game, map, std::span(wanted, wanted_count), take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_count_talks(en_dk_game* game, const en_dk_count_ask* ask, en_dk_take_tally take, void* context) {
  const bool right = game != nullptr && counts_ask_right(ask) && take != nullptr;
  return !right ? EN_DK_WRONG_CALL : guarded([&] {
    return count_talks_for(GameFiles(*game->install, game->oodle.get()), *ask, take, context);
  });
}

std::int32_t en_dk_named_steps(en_dk_game* game, const en_dk_count_ask* ask, const en_dk_step_kind* kinds,
                               std::uint32_t kind_count, en_dk_take_named_step take, void* context,
                               en_dk_named_count* count) {
  en_dk_named_count seen{};
  const std::int32_t answer = guarded([&]() -> std::int32_t {
    if (game == nullptr || !counts_ask_right(ask) || take == nullptr || !step_kinds_right(kinds, kind_count)) {
      return EN_DK_WRONG_CALL;
    }
    return named_steps_for(GameFiles(*game->install, game->oodle.get()), *ask, std::span(kinds, kind_count), take, context,
                           seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_talk_ways(en_dk_game* game, const en_dk_count_ask* ask, const en_dk_ways_ask* ways,
                             en_dk_take_talk_way take, void* context, en_dk_way_count* count) {
  en_dk_way_count seen{};
  const std::int32_t answer = guarded([&]() -> std::int32_t {
    if (game == nullptr || !counts_ask_right(ask) || !ways_ask_right(ways) || take == nullptr) return EN_DK_WRONG_CALL;
    return talk_ways_for(GameFiles(*game->install, game->oodle.get()), *ask, *ways, take, context, seen);
  });
  if (count != nullptr) *count = seen;
  return answer;
}

std::int32_t en_dk_count_voices(en_dk_game* game, const en_dk_count_ask* ask, en_dk_take_tally take, void* context) {
  const bool right = game != nullptr && counts_ask_right(ask) && take != nullptr;
  return !right ? EN_DK_WRONG_CALL : guarded([&] {
    return count_voices_for(*game->install, GameFiles(*game->install, game->oodle.get()), *ask, take, context);
  });
}

std::int32_t en_dk_count_speakers(en_dk_game* game, const en_dk_count_ask* ask, en_dk_take_tally take, void* context) {
  const bool right = game != nullptr && counts_ask_right(ask) && take != nullptr;
  return !right ? EN_DK_WRONG_CALL : guarded([&] {
    return count_speakers_for(*game->install, GameFiles(*game->install, game->oodle.get()), *ask, take, context);
  });
}

std::int32_t en_dk_count_models(en_dk_game* game, std::uint32_t most, en_dk_take_tally take, void* context) {
  const bool right = game != nullptr && most >= 1 && most <= EN_DK_CHARACTERS_MOST && take != nullptr;
  return !right ? EN_DK_WRONG_CALL
                : guarded([&] { return count_models_for(*game->install, game->oodle.get(), most, take, context); });
}

std::int32_t en_dk_count_colours(en_dk_game* game, std::uint32_t most, en_dk_take_tally take, void* context) {
  const bool right = game != nullptr && most >= 1 && most <= EN_DK_CHARACTERS_MOST && take != nullptr;
  return !right ? EN_DK_WRONG_CALL
                : guarded([&] { return count_colours_for(*game->install, game->oodle.get(), most, take, context); });
}

}  // extern "C"
