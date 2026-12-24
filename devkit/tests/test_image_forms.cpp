#include <doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "en/dk/image_forms.hpp"
#include "en/dk/install.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

// An image of one format and size, its pixels all of one byte.
Bytes image(std::uint32_t side, std::uint32_t levels = 1, std::uint32_t dxgi = 98) {
  invented::DdsSpec d{.width = side, .height = side, .levels = levels, .dxgi = dxgi};
  d.pixels.resize(std::size_t{side} * side * 8);
  return invented::dds(d);
}

struct Game {
  std::vector<invented::Stored> files;
  std::optional<Install> install;
  invented::StandInKraken kraken;

  GameFiles open(std::vector<std::pair<std::string, Bytes>> list) {
    for (auto& [path, bytes] : list) files.push_back({path, std::move(bytes), true, true});
    invented::Rng rng(72);
    const invented::Packed p = invented::pack(rng, files, 7);
    InstallFiles f;
    f.executable = std::make_unique<invented::MemoryFile>(Bytes(100));
    f.archives.push_back({std::make_unique<invented::MemoryFile>(invented::write(p.index).plain),
                          std::make_unique<invented::MemoryFile>(p.data), std::nullopt});
    auto game = open_install(std::move(f));
    REQUIRE(game);
    install.emplace(std::move(*game));
    return GameFiles(*install, &kraken);
  }
};

Bytes packed(const Bytes& bytes) {
  return invented::dcx("KRAK", invented::squeeze(bytes), static_cast<std::uint32_t>(bytes.size()));
}

bool is(const ImageForm& f, PixelFormat format, std::uint32_t side, std::uint32_t levels, std::uint32_t images) {
  return f.format == format && f.width == side && f.height == side && f.levels == levels && f.images == images;
}

}  // namespace

TEST_CASE("image forms: the icons of a binder in two, by format, size and levels") {
  invented::BinderSpec spec;
  const Bytes small = invented::textures({{"a", image(8)}}), wide = invented::textures({{"b", image(16, 2)}});
  spec.files = {{0, "x\\MENU_Knowledge_00003.tpf.dcx", packed(small), false},
                {1, "x\\menu_knowledge_00004.tpf.dcx", small, false},
                {2, "x\\MENU_Knowledge_00005.tpf.dcx", packed(wide), false},
                {3, "x\\MENU_Knowledge_00006.tpf.dcx", Bytes(40), false},
                {4, "x\\MENU_Other_00007.tpf.dcx", wide, false},
                {5, "x\\MENU_Knowledge_00005.tpf", small, false}};
  const auto [list, bytes] = invented::split_binder(spec);
  Game game;
  const GameFiles files = game.open({{icons_path(0, false), list}, {icons_path(0, true), bytes}});
  const auto all = image_forms(files, PackKind::Icons, 200);
  REQUIRE(all);
  CHECK(all->places == std::array<std::uint32_t, kPackPlaces>{6, 0, 0});
  CHECK(all->packs == 6);
  CHECK(all->numbers == 4);
  CHECK(all->others == 1);
  CHECK(all->taken == 5);  // not the one that is no icon
  CHECK(all->unread == 1);
  REQUIRE(all->why);
  CHECK(all->why->kind == FaultKind::Malformed);
  CHECK(all->images == 4);
  CHECK(all->odd == 0);
  CHECK(all->largest == wide.size());
  REQUIRE(all->forms.size() == 2);
  CHECK(is(all->forms[0], PixelFormat::Bc7, 8, 1, 3));
  CHECK(is(all->forms[1], PixelFormat::Bc7, 16, 2, 1));

  const auto few = image_forms(files, PackKind::Icons, 2);  // the first of five, and the third
  REQUIRE(few);
  CHECK(few->taken == 2);
  CHECK(few->numbers == 4);
  CHECK(few->images == 2);
  CHECK(few->forms.size() == 2);
  CHECK(image_forms(files, PackKind::Icons, 0).error().kind == FaultKind::NotFound);
  CHECK(image_forms(files, PackKind::Characters, 200).error().kind == FaultKind::NotFound);
}

TEST_CASE("image forms: a binder without an icon has its other packs opened, and one that is none is refused") {
  invented::BinderSpec spec;
  spec.files = {{0, "x\\Something.tpf.dcx", invented::textures({{"a", image(8)}}), false}};
  const auto [list, bytes] = invented::split_binder(spec);
  Game game;
  const GameFiles files = game.open({{icons_path(2, false), list}, {icons_path(2, true), bytes}});
  const auto all = image_forms(files, PackKind::Icons, 200);
  REQUIRE(all);
  CHECK(all->places == std::array<std::uint32_t, kPackPlaces>{0, 0, 1});
  CHECK(all->numbers == 0);
  CHECK(all->others == 1);
  CHECK(all->images == 1);

  Game other;
  const GameFiles none = other.open({{icons_path(0, false), Bytes(80)}, {icons_path(0, true), Bytes(80)}});
  CHECK(image_forms(none, PackKind::Icons, 200).error().kind == FaultKind::Malformed);
  Game half;
  const GameFiles alone = half.open({{icons_path(0, false), list}, {"/menu/other", bytes}});
  CHECK(image_forms(alone, PackKind::Icons, 200).error().kind == FaultKind::NotFound);
}

TEST_CASE("image forms: characters' packs, in each place, with what else a pack holds and what is broken") {
  const Bytes two = invented::textures({{"a", image(16, 5)}, {"b", image(8, 1, 80)}});
  Bytes odd = image(8);
  odd[0] = std::byte{'X'};
  const Bytes strange = invented::textures({{"c", odd}, {"d", image(8, 1, 10)}});
  const auto binder = [](std::vector<invented::Inner> files) {
    invented::BinderSpec spec;
    spec.files = std::move(files);
    return invented::binder(spec);
  };
  // Text beside the textures is passed over; a pack whose second half can't be read counts for nothing.
  const Bytes good = binder({{0, "a.tpf", two, false}, {1, "a.txt", Bytes(12), false}});
  const Bytes broken = binder({{0, "a.tpf", two, false}, {1, "b.tpf", Bytes(two.begin(), two.begin() + 20), false}});
  Game game;
  const GameFiles files = game.open({{character_images_path(12, 0), packed(good)},
                                     {character_images_path(12, 1), good},
                                     {character_images_path(9999, 0), binder({{0, "c.tpf", strange, false}})},
                                     {character_images_path(0, 1), broken}});
  const auto all = image_forms(files, PackKind::Characters, 200);
  REQUIRE(all);
  CHECK(all->places == std::array<std::uint32_t, kPackPlaces>{2, 2, 0});
  CHECK(all->packs == 4);
  CHECK(all->numbers == 3);
  CHECK(all->others == 0);
  CHECK(all->taken == 4);
  CHECK(all->unread == 1);
  CHECK(all->images == 6);
  CHECK(all->odd == 1);
  CHECK(all->odd_why);
  CHECK(all->largest == good.size());
  std::uint32_t told = 0;
  for (const ImageForm& f : all->forms) {
    told += f.images;
    CHECK((f.format == PixelFormat::Other) == (f.code != 0));
  }
  CHECK(told == 5);
  REQUIRE(all->forms.size() == 3);
  CHECK(is(all->forms[0], PixelFormat::Bc4, 8, 1, 2));
  CHECK(is(all->forms[1], PixelFormat::Bc7, 16, 5, 2));
  CHECK(is(all->forms[2], PixelFormat::Other, 8, 1, 1));
  CHECK(all->forms[2].code == 10);
}

TEST_CASE("image forms: the places are read by pattern, and an icon's number by its name") {
  CHECK(icons_path(0, false) == "/menu/hi/00_solo.tpfbhd");
  CHECK(icons_path(1, true) == "/menu/00_solo.tpfbdt");
  CHECK(character_images_path(7, 0) == "/chr/c0007_h.texbnd.dcx");
  CHECK(character_images_path(2160, 1) == "/chr/c2160_l.texbnd.dcx");
  CHECK(character_images_path(9999, 2) == "/chr/c9999.texbnd.dcx");
  CHECK(icon_number("C:\\x\\MENU_Knowledge_00010.tpf.dcx") == 10);
  CHECK(icon_number("menu_knowledge_123456789") == 123'456'789);
  for (const char* none : {"", "menu_knowledge_", "menu_knowledge_.tpf", "menu_knowledge_12a.tpf", "menu_other_12.tpf",
                           "menu_knowledge_1234567890.tpf", "xmenu_knowledge_1.tpf"}) {
    CHECK_FALSE(icon_number(none));
  }
}
