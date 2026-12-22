#include <doctest.h>

#include <optional>
#include <string>
#include <utility>

#include "en/dk/install.hpp"
#include "en/dk/map_tiles.hpp"
#include "en/dk/pixels.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

// A tile of 8 by 8 pixels in one colour, BC1, as the 16 bits of its blocks.
Bytes picture(const std::string& name, unsigned colour) {
  invented::DdsSpec d{.width = 8, .height = 8, .levels = 1, .dxgi = 71};
  for (int block = 0; block < 4; ++block) {
    d.pixels.push_back(static_cast<std::byte>(colour & 0xff));
    d.pixels.push_back(static_cast<std::byte>(colour >> 8));
    d.pixels.resize(d.pixels.size() + 6);
  }
  return invented::textures({{name, invented::dds(d)}});
}

struct Tiles {
  std::vector<invented::Stored> files;
  std::optional<Install> install;

  GameFiles open(const Bytes& list, const Bytes& bytes) {
    files = {{std::string(kTilesPath), list, true, true}, {std::string(kTileBytesPath), bytes, true, true}};
    invented::Rng rng(71);
    const invented::Packed p = invented::pack(rng, files, 7);
    InstallFiles f;
    f.executable = std::make_unique<invented::MemoryFile>(Bytes(100));
    f.archives.push_back({std::make_unique<invented::MemoryFile>(invented::write(p.index).plain),
                          std::make_unique<invented::MemoryFile>(p.data), std::nullopt});
    auto game = open_install(std::move(f));
    REQUIRE(game);
    install.emplace(std::move(*game));
    return GameFiles(*install, nullptr);
  }
};

}  // namespace

TEST_CASE("map tiles: each by its numbers, and what isn't one is told apart") {
  invented::BinderSpec spec;
  spec.files = {{0, "x\\MENU_MapTile_M10_L1_02_03_00000004.tpf.dcx", picture("a", 0xf800), false},
                {1, "x\\Something.else", Bytes(8), false},
                {2, "x\\MENU_MapTile_M00_L0_03_07_00000000.tpf.dcx", picture("b", 0x07e0), false},
                {3, "x\\MENU_MapTile_M00_L0_03_07_0000000A.tpf.dcx", picture("c", 0x001f), false},
                {4, "x\\MENU_MapTile_M00_L0_03_08_00000000.tpf.dcx", Bytes(40), false},
                {5, "x\\MENU_MapTile_M00_L0_03_09_00000000.tpf.dcx", invented::textures({}), false}};
  const auto [list, bytes] = invented::split_binder(spec);
  Tiles game;
  const GameFiles files = game.open(list, bytes);
  auto opened = MapTiles::open(files);
  REQUIRE(opened);
  const MapTiles tiles = std::move(*opened);  // what it points into goes with it
  CHECK(tiles.list().files().size() == 6);
  REQUIRE(tiles.places().size() == 5);
  CHECK(tiles.places().front().number == 2);
  CHECK(tiles.places().back().number == 0);

  const auto colour = [&](TileName name) {
    const auto tile = tiles.read(files, name);
    REQUIRE(tile);
    CHECK(tile->image.width == 8);
    const auto pixels = to_rgba(tile->image);
    REQUIRE(pixels);
    return (*pixels)[0] << 16 | (*pixels)[1] << 8 | (*pixels)[2];
  };
  CHECK(colour({10, 1, 2, 3, 4}) == 0xff0000);
  CHECK(colour({0, 0, 3, 7, 0}) == 0x00ff00);
  CHECK(colour({0, 0, 3, 7, 10}) == 0x0000ff);
  CHECK(tiles.has({0, 0, 3, 7, 10}));
  for (const TileName& none : {TileName{0, 0, 3, 7, 2}, TileName{10, 1, 3, 2, 4}, TileName{99, 9, 99, 99, ~0u}}) {
    CHECK_FALSE(tiles.has(none));
    CHECK(tiles.read(files, none).error().kind == FaultKind::NotFound);
  }
  CHECK(tiles.read(files, {0, 0, 3, 8, 0}).error().kind == FaultKind::Malformed);  // no pack
  CHECK(tiles.read(files, {0, 0, 3, 9, 0}).error().kind == FaultKind::Malformed);  // an empty one
  CHECK(tiles.bytes(files, 6).error().kind == FaultKind::NotFound);
}

TEST_CASE("map tiles: a list that is none, and a game without tiles") {
  Tiles game;
  const GameFiles files = game.open(Bytes(80), Bytes(80));
  CHECK(MapTiles::open(files).error().kind == FaultKind::Malformed);
  Tiles other;
  const GameFiles none = other.open(Bytes(80), Bytes(80));
  other.files.clear();
  CHECK(none.find("/menu/none").error().kind == FaultKind::NotFound);
}
