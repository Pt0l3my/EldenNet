#include <doctest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>

#include "devkit_cmd.hpp"
#include "en/dk/install.hpp"
#include "invented_map.hpp"
#include "map_check.hpp"
#include "say.hpp"
#include "text_check.hpp"

namespace cmd = en::dk::cmd;
using namespace en::dk;
using invented::Bytes;

namespace {

// A game in memory: one archive with the files a test puts in it.
struct Game {
  std::vector<invented::Stored> files;
  std::optional<Install> install;
  invented::StandInKraken kraken;

  void put(const std::string& path, const Bytes& bytes, bool packed = true) {
    files.push_back({path, packed ? pack(bytes) : bytes, true, true});
  }
  static Bytes pack(const Bytes& bytes) {
    return invented::dcx("KRAK", invented::squeeze(bytes), static_cast<std::uint32_t>(bytes.size()));
  }
  cmd::GameFiles open(bool oodle = true) {
    invented::Rng rng(330);
    const invented::Packed p = invented::pack(rng, files, 7);
    InstallFiles f;
    f.executable = std::make_unique<invented::MemoryFile>(Bytes(100));
    f.archives.push_back({std::make_unique<invented::MemoryFile>(invented::write(p.index).plain),
                          std::make_unique<invented::MemoryFile>(p.data), std::nullopt});
    auto game = open_install(std::move(f));
    REQUIRE(game);
    install.emplace(std::move(*game));
    return cmd::GameFiles(*install, oodle ? &kraken : nullptr);
  }
};

// A flat square of land, `side` metres across, at one height.
Bytes land(float side, float height) {
  const float h = side / 2;
  invented::ModelSpec s;
  s.meshes.push_back({.corners = {{-h, height, -h}, {h, height, -h}, {h, height, h}, {-h, height, h}},
                      .sets = {{.numbers = {0, 1, 2, 0, 2, 3}}}});
  invented::BinderSpec binder;
  binder.files = {{0, "a word.txt", Bytes(9), false}, {1, "land.flver", invented::model(s), false}};
  return invented::binder(binder);
}

std::string two(unsigned n) { return {static_cast<char>('0' + n / 10), static_cast<char>('0' + n % 10)}; }

constexpr MapId kLarge{60, 0, 0, 2}, kMiddle{60, 0, 0, 1}, kSmall{60, 1, 0, 0}, kFar{60, 0, 0, 99}, kCave{12, 3, 0, 0};

// A square's placement file with one piece for each small tile, and the pieces themselves.
void put_square(Game& g, MapId map, const char* before, const std::vector<std::pair<unsigned, unsigned>>& tiles,
                float height, bool placed) {
  invented::PlacementSpec s;
  s.version = map.last == 2 ? 74 : 73;
  s.models.push_back({1, "c0000"});  // a figure, which lies elsewhere
  for (const auto& [column, row] : tiles) {
    const std::string model = std::string("m") + before + two(column) + two(row) + "00";
    invented::PlacedPart part{.type = 0, .model = static_cast<std::int32_t>(s.models.size()), .scale = {1, 1, 1}};
    if (placed) {
      const float middle = static_cast<float>((1 << map.last) - 1) / 2;
      part.position = {(static_cast<float>(column) - middle) * 256, 0, (static_cast<float>(row) - middle) * 256};
    }
    s.models.push_back({0, model});
    s.parts.push_back(part);
    // One tile of the large square stands half a metre higher than the others.
    const float more = map.last == 2 && column == 3 && row == 3 ? 0.5f : 0;
    g.put(*piece_path(map, model), land(256, height + more));
  }
  s.parts.push_back({.type = 2, .model = 0, .position = {5, 0, 5}, .scale = {1, 1, 1}});
  g.put(placement_path(map), invented::placement(s));
}

Game map_game() {
  Game g;
  std::vector<std::pair<unsigned, unsigned>> all;
  for (unsigned row = 0; row < 4; ++row) {
    for (unsigned column = 0; column < 4; ++column) all.emplace_back(column, row);
  }
  put_square(g, kLarge, "05", all, 10, true);
  put_square(g, kMiddle, "05", {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, 10.25f, true);
  put_square(g, kSmall, "", {{1, 0}}, 10.5f, false);
  put_square(g, kCave, "", {{0, 0}, {0, 1}}, -5, false);
  // The far view names a piece for this square and one for another, which is not there and not asked for.
  invented::PlacementSpec far;
  far.models = {{0, "m900000"}, {0, "m900100"}};
  far.parts = {{.type = 0, .model = 0, .scale = {1, 1, 1}},
               {.type = 0, .model = 1, .turn = {0, 1, 0}, .scale = {2, 1, 1}}};
  g.put(placement_path(kFar), invented::placement(far));
  g.put(*piece_path(kFar, "m900000"), land(1024, 12));

  invented::BmpSpec first{.width = 256, .height = 256}, second = first;
  for (std::uint32_t i = 0; i < 256 * 256; ++i) {
    first.pixels.push_back(i % 5 << 16 | i % 3 << 8);
    second.pixels.push_back(i % 7);
  }
  invented::BinderSpec images;
  images.files = {{0, "one", invented::bmp(first), false}, {1, "two", invented::bmp(second), false}};
  g.put(area_image_path(kLarge), invented::binder(images));

  // Tiles: one place with three of its four variants and one that is none of them; one the masks say is not there; one
  // of a sheet without masks.
  const std::string masks =
      "<MapTileMaskList id=\"0\">\r\n<MapTileMask exists=\"1\" id=\"307\" mask=\"5\" />\r\n"
      "<MapTileMask exists=\"0\" id=\"308\" mask=\"0\" />\r\n</MapTileMaskList>";
  const auto plain = std::as_bytes(std::span(masks));
  invented::BinderSpec mask_files;
  mask_files.files = {{0, "x\\MENU_MapTile_M00.mtmsk", Bytes(plain.begin(), plain.end()), false},
                      {1, "x\\Something.else", Bytes(3), false}};
  g.put(std::string(kTileMasksPath), invented::binder(mask_files));
  invented::BinderSpec tiles;
  for (const char* name : {"M00_L0_03_07_00000000", "M00_L0_03_07_00000001", "M00_L0_03_07_00000005",
                           "M00_L0_03_07_00000002", "M00_L0_03_08_00000001", "M12_L1_00_00_00000000"}) {
    const std::string own = std::string("MENU_MapTile_") + name;
    invented::DdsSpec d{.width = 8, .height = 8, .levels = 1, .dxgi = 98};
    d.pixels = Bytes(64, std::byte{3});
    tiles.files.push_back({static_cast<std::int32_t>(tiles.files.size()), "x\\" + own + ".tpf.dcx",
                           Game::pack(invented::textures({{own, invented::dds(d)}})), false});
  }
  auto [list, bytes] = invented::split_binder(tiles);
  g.put(std::string(kTilesPath), list, false);
  g.put(std::string(kTileBytesPath), bytes, false);
  return g;
}

cmd::MapPlan plan() {
  cmd::MapPlan p;
  p.squares.push_back({kLarge, kSmall, kMiddle, kFar});
  p.others.push_back(kCave);
  p.image_areas = {60};
  p.image_columns = 2;
  p.image_rows = 2;
  return p;
}

const cmd::MapCount& of(const cmd::MapCheck& m, MapId map) {
  const auto at = std::find_if(m.maps.begin(), m.maps.end(), [&](const cmd::MapCount& c) { return c.map == map; });
  REQUIRE(at != m.maps.end());
  return *at;
}

bool clean(const std::string& text, const en::gal::report::Vocabulary& vocabulary) {
  const en::gal::report::Vocabulary* known[] = {&vocabulary};
  return en::gal::report::lint(text, known).has_value();
}

}  // namespace

TEST_CASE("map check: the pieces, how they stand and how their ground meets") {
  Game g = map_game();
  const cmd::GameFiles files = g.open();
  const cmd::MapCheck m = cmd::check_map(files, plan(), {});
  CHECK(m.complete());
  REQUIRE(m.maps.size() == 5);
  const cmd::MapCount& large = of(m, kLarge);
  CHECK(large.models == 17);
  CHECK(large.parts == 17);
  CHECK(large.version == 74);
  CHECK(of(m, kSmall).version == 73);
  CHECK(large.by_type[0] == 16);
  CHECK(large.by_type[2] == 1);
  CHECK(large.pieces.named == 16);
  CHECK(large.pieces.read == 16);
  CHECK(large.pieces.triangles == 32);
  CHECK(large.pieces.height.low == 10);
  CHECK(large.pieces.height.high == 10.5f);
  CHECK(large.placed.as_numbered == 16);
  CHECK(large.placed.farther == 16);
  CHECK(large.placed.turned + large.placed.scaled == 0);
  CHECK(of(m, kSmall).placed.at_origin == 1);
  CHECK(of(m, kSmall).placed.as_numbered == 1);
  CHECK(of(m, kCave).pieces.read == 2);
  const cmd::MapCount& far = of(m, kFar);
  CHECK(far.pieces.named == 1);  // the other one is another square's
  CHECK(far.placed.parts == 2);
  CHECK(far.placed.turned == 1);
  CHECK(far.placed.scaled == 1);

  REQUIRE(m.squares.size() == 1);
  const cmd::SquareCheck& s = m.squares[0];
  CHECK(s.samples == 256 * 256);
  CHECK(s.covered == s.samples);
  CHECK(s.top.low == 10);
  CHECK(s.top.high == 10.5f);
  CHECK(s.edge_samples == 24 * 128);
  CHECK(s.edges.samples == s.edge_samples);
  CHECK(s.edges.median_mm == 0);
  CHECK(s.edges.largest_mm == 500);  // two of the 24 borders are the higher tile's
  CHECK(s.edges.root_mean_square_mm == 144);
  CHECK(s.far.samples == s.covered);
  CHECK(s.far.median_mm == 2000);
  CHECK(s.far.largest_mm == 2000);
  CHECK_FALSE(s.full);
  REQUIRE(m.levels.size() == 2);
  CHECK(m.levels[0].against == 1);
  CHECK(m.levels[0].steps.median_mm == 250);
  CHECK(m.levels[1].against == 2);
  CHECK(m.levels[1].steps.samples == 64 * 64);
  CHECK(m.levels[1].steps.largest_mm == 500);
}

TEST_CASE("map check: the areas' images, the tiles and their masks") {
  Game g = map_game();
  const cmd::GameFiles files = g.open();
  const cmd::MapCheck m = cmd::check_map(files, plan(), {});
  REQUIRE(m.images.size() == 1);
  CHECK(m.images[0].squares == 1);
  CHECK(m.images[0].images == 2);
  CHECK(m.images[0].odd == 0);
  CHECK(m.images[0].values[0] == std::array<std::uint64_t, 3>{5, 3, 1});
  CHECK(m.images[0].values[1] == std::array<std::uint64_t, 3>{1, 1, 7});

  const cmd::TileCheck& t = m.tiles;
  CHECK(t.files == 6);
  CHECK(t.odd_names == 0);
  CHECK(t.mask_files == 1);
  REQUIRE(t.sheets.size() == 2);
  const cmd::SheetCount& zero = t.sheets[0];
  CHECK(zero.sheet == 0);
  CHECK(zero.files == 5);
  CHECK(zero.places == 2);
  CHECK(zero.entries == 2);
  CHECK(zero.existing == 1);
  CHECK(zero.wanted == 4);
  CHECK(zero.there == 3);
  CHECK(zero.left_over == 2);
  CHECK(zero.left_over_places == 2);
  CHECK(t.sheets[1].sheet == 12);
  CHECK(t.sheets[1].files == 1);
  CHECK(t.sheets[1].entries + t.sheets[1].left_over == 0);
  CHECK(t.looked == 6);
  CHECK(t.textures == 6);
  CHECK(t.same_name == 6);
  CHECK(t.bytes == 6 * 64);
  REQUIRE(t.kinds.size() == 1);
  CHECK(t.kinds[0].format == PixelFormat::Bc7);
  CHECK(t.kinds[0].count == 6);

  const auto text = cmd::write_report(m);
  REQUIRE(text);
  CHECK(clean(*text, cmd::map_vocabulary()));
  for (const char* word : {"m05", "maptile", "MENU", "land", "/map", "flver"}) {
    CAPTURE(word);
    CHECK(text->find(word) == std::string::npos);
  }
}

TEST_CASE("map check: tiles that belong side by side meet, and rows count from below") {
  // Two by two tiles of two by two blocks: red rises by the block to the right, green by the block upwards.
  Game g;
  invented::BinderSpec tiles;
  std::string masks = "<MapTileMaskList id=\"0\">\r\n";
  for (unsigned column = 0; column < 2; ++column) {
    for (unsigned row = 0; row < 2; ++row) {
      Bytes blocks;
      for (const unsigned up : {1u, 0u}) {  // the upper blocks stand first
        for (const unsigned right : {0u, 1u}) {
          const unsigned colour = (4 * (2 * column + right)) << 11 | (8 * (2 * row + up)) << 5;
          blocks.push_back(static_cast<std::byte>(colour & 0xff));
          blocks.push_back(static_cast<std::byte>(colour >> 8));
          blocks.resize(blocks.size() + 6);
        }
      }
      for (const char* pieces : {"00000000", "00000002"}) {
        invented::DdsSpec d{.width = 8, .height = 8, .levels = 1, .dxgi = 71};
        d.pixels = pieces[7] == '2' ? blocks : Bytes(32, std::byte{0xff});  // only the whole variant counts
        const std::string place = "0" + std::to_string(column) + "_0" + std::to_string(row);
        const std::string own = "MENU_MapTile_M00_L0_" + place + "_" + pieces;
        tiles.files.push_back({static_cast<std::int32_t>(tiles.files.size()), "x\\" + own + ".tpf.dcx",
                               Game::pack(invented::textures({{own, invented::dds(d)}})), false});
      }
      masks += "<MapTileMask exists=\"1\" id=\"" + std::to_string(100 * column + row) + "\" mask=\"2\" />\r\n";
    }
  }
  masks += "</MapTileMaskList>";
  const auto plain = std::as_bytes(std::span(masks));
  invented::BinderSpec mask_files;
  mask_files.files = {{0, "x\\MENU_MapTile_M00.mtmsk", Bytes(plain.begin(), plain.end()), false}};
  g.put(std::string(kTileMasksPath), invented::binder(mask_files));
  auto [list, bytes] = invented::split_binder(tiles);
  g.put(std::string(kTilesPath), list, false);
  g.put(std::string(kTileBytesPath), bytes, false);
  const cmd::GameFiles files = g.open();
  const cmd::TileCheck t = cmd::check_tiles(files, {});
  CHECK_FALSE(t.fault);
  CHECK_FALSE(t.mask_fault);
  const cmd::JoinCheck& j = t.joins;
  CHECK(j.tiles == 4);
  CHECK(j.decoded == 8);  // each itself, two with a neighbour to the right and two with one above
  CHECK(j.refused.all() == 0);
  CHECK(j.inside.pairs == 8);
  CHECK(j.right.pairs == 2);
  CHECK(j.right.points == 16);
  CHECK(j.above.pairs == 2);
  CHECK(j.wrong_way.pairs == 2);
  // A block's step is 4 of 31 or 8 of 63, some 33 of 255 in one colour of the three; the wrong way round it is three.
  for (const cmd::JoinCheck::Steps& s : {j.inside, j.right, j.above}) {
    CHECK(s.mean() >= 1'060);
    CHECK(s.mean() <= 1'110);
  }
  CHECK(j.wrong_way.mean() >= 3'200);
}

TEST_CASE("map check: what can't be read is counted, and the rest goes on") {
  SUBCASE("no unpacker") {
    Game g = map_game();
    const cmd::GameFiles files = g.open(false);
    const cmd::MapCheck m = cmd::check_map(files, plan(), {});
    CHECK_FALSE(m.complete());
    for (const cmd::MapCount& c : m.maps) {
      REQUIRE(c.fault);
      CHECK(c.fault->kind == FaultKind::NoOodle);
    }
    CHECK(m.tiles.files == 6);
    REQUIRE(m.tiles.mask_fault);
    CHECK(m.tiles.refused.of[static_cast<std::size_t>(FaultKind::NoOodle)] == 6);
    REQUIRE(m.tiles.refused.first);
    CHECK(m.tiles.refused.first->kind == FaultKind::NoOodle);
    const auto text = cmd::write_report(m);
    REQUIRE(text);
    CHECK(clean(*text, cmd::map_vocabulary()));
  }
  SUBCASE("a piece that is not there, one that holds no model and a tile that is none") {
    Game g = map_game();
    std::erase_if(g.files, [](const invented::Stored& s) { return s.path == *piece_path(kCave, "m000000"); });
    invented::BinderSpec none;
    none.files = {{0, "none", Bytes(4), false}};
    for (invented::Stored& s : g.files) {
      if (s.path == *piece_path(kCave, "m000100")) s.bytes = Game::pack(invented::binder(none));
    }
    const cmd::GameFiles files = g.open();
    const cmd::MapCheck m = cmd::check_map(files, plan(), {});
    CHECK_FALSE(m.complete());
    CHECK(of(m, kCave).pieces.named == 2);
    CHECK(of(m, kCave).pieces.read == 0);
    CHECK(of(m, kCave).pieces.refused.of[static_cast<std::size_t>(FaultKind::NotFound)] == 2);
    CHECK(of(m, kLarge).pieces.read == 16);
  }
}

TEST_CASE("text check: how many numbers and texts, and never a text") {
  // A word that would show wherever a text got out, in a table and in a file that is no table.
  const std::u16string word = u"Quillonberry";
  const Bytes table =
      invented::text_table({{5, {word, std::nullopt, u""}}, {900, {u"a\u0001b", std::u16string{0xd83d}}}});
  Bytes none;
  for (const char16_t c : word + word + word) {
    none.push_back(static_cast<std::byte>(c & 0xff));
    none.push_back(static_cast<std::byte>(c >> 8));
  }
  Game g;
  invented::BinderSpec items;
  items.form = 0x2e;  // with numbers
  items.files = {{10, "Quillonberry.fmg", table, false}, {11, "b.fmg", invented::text_table({{1, {u"x"}}}), false}};
  g.put(text_path("engus", TextBinder::Items, TextLayer::Base), invented::binder(items));
  g.put(text_path("engus", TextBinder::Menus, TextLayer::Base), invented::binder(items));
  g.put(text_path("engus", TextBinder::Items, TextLayer::Second), invented::binder(items));
  {
    const cmd::GameFiles files = g.open();
    const cmd::TextCheck t = cmd::check_text(files);
    CHECK(t.complete());
    REQUIRE(t.binders.size() == 6);
    const cmd::TextBinderCount& b = t.binders[0];
    CHECK_FALSE(b.fault);
    CHECK(b.files == 2);
    REQUIRE(b.tables.size() == 2);
    CHECK(b.tables[0].number == 10);
    CHECK(b.tables[0].numbers == 5);
    CHECK(b.tables[0].without_text == 1);
    CHECK(b.tables[0].empty == 1);
    CHECK(b.tables[0].broken == 2);
    REQUIRE(t.binders[2].fault);  // the first expansion's is not there, and that is no fault of the game's
    CHECK(t.binders[2].fault->kind == FaultKind::NotFound);
  }
  items.files.push_back({12, "c.fmg", none, false});
  g.files.clear();
  g.put(text_path("engus", TextBinder::Items, TextLayer::Base), invented::binder(items));
  const cmd::GameFiles files = g.open();
  const cmd::TextCheck t = cmd::check_text(files);
  CHECK_FALSE(t.complete());
  CHECK(t.binders[0].refused.all() == 1);
  CHECK(t.binders[0].tables.size() == 2);
  CHECK(t.binders[1].fault);
  const auto text = cmd::write_report(t);
  REQUIRE(text);
  CHECK(clean(*text, cmd::text_vocabulary()));
  for (const char* part : {"uill", "berry", "msg", "engus", "fmg"}) CHECK(text->find(part) == std::string::npos);
}

TEST_CASE("scripts: which hold a number, whole and at its place, and which are none") {
  const auto script = [](std::initializer_list<std::uint32_t> numbers, std::size_t shift = 0) {
    Bytes b = {std::byte{'E'}, std::byte{'V'}, std::byte{'D'}, std::byte{0}};
    b.resize(4 + shift);
    for (const std::uint32_t n : numbers) {
      for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::byte>(n >> (8 * i) & 0xff));
    }
    return b;
  };
  constexpr std::uint32_t kOne = 523'350'010, kTwo = 33'209'000, kNone = 523'350'011, kEntity = 1'043'360'700;
  const std::vector<MapId> maps = {{12, 3, 0, 0}, {60, 43, 36, 0}, {60, 43, 36, 10}, {61, 1, 1, 0}, {10, 0, 0, 0}};
  Game g;
  g.put(script_path(maps[0]), script({kOne, 7, kOne, kEntity}));
  g.put(script_path(maps[1]), script({kOne, kTwo}, 1));  // at places where no script has a number
  g.put(script_path(maps[2]), script({kTwo}));
  g.put(std::string(kCommonScriptPath), script({kTwo, kTwo}));
  g.put(std::string(kSharedScriptPath), script({}));
  const std::array<std::uint32_t, 5> numbers = {kTwo, kOne, kNone, kOne, 0};
  const auto check = [&](unsigned threads) {
    const cmd::GameFiles files = g.open();
    return cmd::check_scripts(*g.install, files, maps, numbers, {kEntity, kEntity, 7, kNone, 0}, threads);
  };
  for (const unsigned threads : {1u, 4u}) {
    const cmd::ScriptCheck s = check(threads);
    CHECK(s.complete());
    CHECK(s.asked == 7);
    CHECK(s.scripts == 5);
    CHECK(s.read == 5);
    CHECK(s.common == 2);
    REQUIRE(s.numbers.size() == 3);  // each once, the lowest first
    CHECK(s.numbers[0].number == kTwo);
    CHECK(s.numbers[0].scripts == 2);
    CHECK(s.numbers[0].common == 1);
    CHECK(s.numbers[0].places == 3);
    CHECK(s.numbers[0].odd_places == 1);
    CHECK(s.numbers[0].maps == std::vector<MapId>{maps[2]});
    CHECK(s.numbers[1].number == kOne);
    CHECK(s.numbers[1].scripts == 1);
    CHECK(s.numbers[1].places == 2);
    CHECK(s.numbers[1].odd_places == 1);
    CHECK(s.numbers[1].maps == std::vector<MapId>{maps[0]});
    CHECK(s.numbers[2].scripts == 0);
    CHECK(s.known == 2);  // 7 is too short to look for
    CHECK(s.known_found == 1);
  }
  g.put(script_path(maps[4]), Bytes(40, std::byte{'x'}));
  g.put(script_path(maps[3]), Bytes(2));
  cmd::MapCheck m;
  m.scripts = check(2);
  CHECK(m.scripts->scripts == 7);
  CHECK(m.scripts->read == 5);
  CHECK(m.scripts->refused.of[static_cast<std::size_t>(FaultKind::Malformed)] == 2);
  CHECK_FALSE(m.scripts->complete());
  const auto text = cmd::write_report(m);
  REQUIRE(text);
  CHECK(clean(*text, cmd::map_vocabulary()));
  CHECK(text->find("523350010") != std::string::npos);   // asked about, so it is ours to say
  CHECK(text->find("1043360700") == std::string::npos);  // read from the game's files
  CHECK(text->find("\"search\": \"weak\"") != std::string::npos);
}

TEST_CASE("scripts: a number in none of them says something only when the search finds what others hold") {
  const auto proof = [](std::uint64_t known, std::uint64_t found) {
    cmd::ScriptCheck s;
    s.known = known;
    s.known_found = found;
    return s.proof();
  };
  CHECK(proof(0, 0) == cmd::ScriptProof::Untried);
  CHECK(proof(19, 19) == cmd::ScriptProof::Weak);
  CHECK(proof(400, 19) == cmd::ScriptProof::Weak);
  CHECK(proof(400, 20) == cmd::ScriptProof::Good);
  CHECK(proof(4000, 199) == cmd::ScriptProof::Weak);
}

TEST_CASE("scripts: the maps asked for are each asked for once") {
  std::vector<MapId> maps = cmd::script_maps();
  const auto number = [](const MapId& m) { return m.area << 24 | m.column << 16 | m.row << 8 | m.last; };
  std::vector<int> all;
  for (const MapId& m : maps) all.push_back(number(m));
  std::sort(all.begin(), all.end());
  CHECK(std::adjacent_find(all.begin(), all.end()) == all.end());
  for (const MapId want : {MapId{12, 3, 0, 0}, MapId{60, 12, 16, 2}, MapId{61, 48, 40, 0}, MapId{60, 45, 36, 10}}) {
    CHECK(std::find(maps.begin(), maps.end(), want) != maps.end());
  }
}

namespace {

struct Folder {
  std::filesystem::path path;
  explicit Folder(const char* name) : path(std::filesystem::temp_directory_path() / name) {
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
  }
  ~Folder() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
  std::filesystem::path put(const std::filesystem::path& name, const std::string& text) const {
    std::filesystem::create_directories((path / name).parent_path());
    std::ofstream(path / name, std::ios::binary) << text;
    return path / name;
  }
};

}  // namespace

TEST_CASE("talk lines: the reports of a folder, and nothing of any other file") {
  const Folder f("en-devkit-talk");
  const auto one = f.put("a/lodestar-found.json",
                         R"({"world":{"talk_lines":[{"line_number":905},{"line_number":7},{"line_number":905}]}})");
  f.put("b/c/Lodestar-Found (2).JSON", R"({"world":{"talk_lines":[{"line_number":4294967295},{"line_number":-3},
    {"line_number":"6"},{"other":1},8,{"line_number":5}]}})");
  f.put("d/lodestar-found.json", R"({"world":{"state_frames":3}})");
  f.put("e/lodestar-found.json", "{");
  f.put("e/other.json", R"({"world":{"talk_lines":[{"line_number":11}]}})");
  f.put("1/2/3/4/5/6/7/lodestar-found.json", R"({"world":{"talk_lines":[{"line_number":12}]}})");
  const cmd::TalkLines all = cmd::find_talk_lines(f.path);
  CHECK(all.files == 4);
  CHECK(all.refused == 1);
  CHECK(all.with_lines == 2);
  CHECK(all.odd == 1);
  CHECK_FALSE(all.cut);
  CHECK(all.numbers == std::vector<std::int32_t>{5, 7, 905});
  CHECK(cmd::find_talk_lines(one).numbers == std::vector<std::int32_t>{7, 905});
  const cmd::TalkLines none = cmd::find_talk_lines(f.path / "nothing here");
  CHECK(none.files == 0);
  CHECK(none.numbers.empty());

  // Against the tables: 5 has a text, 6 a number alone and 905 nothing, and the last layer's binder is the one asked.
  Game g;
  invented::BinderSpec old, menus;
  old.form = menus.form = 0x2e;
  old.files = {{1, "a.fmg", invented::text_table({{1, {u"x"}}}), false}};
  menus.files = {{1, "a.fmg", invented::text_table({{5, {u"Quillonberry", std::nullopt}}}), false},
                 {360, "b.fmg", invented::text_table({{5, {std::nullopt, std::nullopt}}}), false},
                 {2, "c.fmg", invented::text_table({{80, {u"x"}}}), false}};
  for (const TextBinder b : {TextBinder::Items, TextBinder::Menus}) {
    g.put(text_path("engus", b, TextLayer::Base), invented::binder(old));
  }
  g.put(text_path("engus", TextBinder::Menus, TextLayer::First), invented::binder(menus));
  const cmd::GameFiles files = g.open();
  cmd::TalkLines spoken = all;
  spoken.numbers = {5, 6, 905};
  const cmd::TextCheck t = cmd::check_text(files, spoken);
  REQUIRE(t.lines);
  CHECK(t.lines->layer == TextLayer::First);
  CHECK(t.lines->with_text == 1);
  CHECK(t.lines->nowhere == 1);
  REQUIRE(t.lines->tables.size() == 2);
  CHECK(t.lines->tables[0].number == 1);
  CHECK(t.lines->tables[0].with_text == 1);
  CHECK(t.lines->tables[0].without_text == 1);
  CHECK(t.lines->tables[1].number == 360);
  CHECK(t.lines->tables[1].without_text == 2);
  const auto text = cmd::write_report(t);
  REQUIRE(text);
  CHECK(clean(*text, cmd::text_vocabulary()));
  CHECK(text->find("905") == std::string::npos);
  CHECK_FALSE(cmd::check_text(files).lines);
}

template <class T>
concept CanBeSaid = requires(T value) { cmd::say("{}", value); };
// A log is sent, so nothing but a word of ours and a whole number can be put into one.
static_assert(CanBeSaid<cmd::Word> && CanBeSaid<int> && CanBeSaid<std::uint64_t> && CanBeSaid<std::uint8_t>);
static_assert(!CanBeSaid<const char*> && !CanBeSaid<std::string> && !CanBeSaid<std::string_view> && !CanBeSaid<char> &&
              !CanBeSaid<std::filesystem::path> && !CanBeSaid<double>);

TEST_CASE("log: it stands beside its report and has every line that was said") {
  const std::filesystem::path report = std::filesystem::temp_directory_path() / "en-devkit-said.json";
  cmd::keep_log(report.string());
  cmd::say("{} of {} {}", 3, std::uint64_t{0xffff'ffff'ffff'ffff}, cmd::Word("words"));
  cmd::complain("{} below\nand a second line", std::numeric_limits<std::int64_t>::min());
  cmd::complain_of("a file", {FaultKind::TooLarge, 16, 70'000, 65'536});
  std::ifstream in(cmd::log_of(report.string()));
  const std::string kept{std::istreambuf_iterator<char>(in), {}};
  CHECK(kept.find("devkit, build ") != std::string::npos);
  for (const char* line : {" s  3 of 18446744073709551615 words\n", " s  -9223372036854775808 below\n",
                           " s  and a second line\n", " s  a file: too large at 16, 70000 against 65536\n"}) {
    CAPTURE(line);
    CHECK(kept.find(line) != std::string::npos);
  }
  CHECK(cmd::log_of("a/devkit-map.json") == "a/devkit-map-log.txt");
  CHECK(cmd::log_of("report") == "report-log.txt");
}
