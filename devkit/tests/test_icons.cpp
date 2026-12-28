// The game's icons by their numbers: which quality one is read from, the numbers beside it, and one pack at a time.
#include <doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/icons.hpp"
#include "en/dk/install.hpp"
#include "en/dk/paths.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

struct Game {
  std::vector<invented::Stored> files;
  std::optional<Install> install;
  invented::StandInKraken kraken;

  GameFiles open(std::vector<std::pair<std::string, Bytes>> list) {
    for (auto& [path, bytes] : list) files.push_back({path, std::move(bytes), true, true});
    invented::Rng rng(73);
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

Bytes of(char letter) { return Bytes(20, static_cast<std::byte>(letter)); }

// A binder in two whose files are these numbers' icons, each of one letter; a number of -1 is no icon.
std::pair<Bytes, Bytes> binder(const std::vector<std::pair<int, char>>& icons) {
  invented::BinderSpec spec;
  for (const auto& [number, letter] : icons) {
    const std::string name = number < 0 ? "Other" : "Knowledge_" + std::to_string(number);
    const auto id = static_cast<std::int32_t>(spec.files.size());
    spec.files.push_back({id, "x\\MENU_" + name + ".tpf.dcx", of(letter), false});
  }
  return invented::split_binder(spec);
}

}  // namespace

TEST_CASE("icons: the high quality first, the low one where that is missing, and the numbers beside one") {
  const auto [high, high_bytes] = binder({{30, 'a'}, {7, 'b'}, {-1, 'c'}, {30, 'd'}});
  const auto [low, low_bytes] = binder({{12, 'e'}, {7, 'f'}, {0, 'g'}, {-1, 'h'}});
  Game game;
  const GameFiles files = game.open({{icons_path(0, false), high}, {icons_path(0, true), high_bytes},
                                     {icons_path(2, false), low}, {icons_path(2, true), low_bytes}});
  auto opened = Icons::open(files);
  REQUIRE(opened);
  const Icons icons = std::move(*opened);  // what the lists point into goes with them
  REQUIRE(icons.places().size() == 4);
  std::string read, quality;
  for (const Icons::Place& p : icons.places()) {
    const auto bytes = icons.read(files, p);
    REQUIRE(bytes);
    REQUIRE(bytes->size() == 20);
    read += static_cast<char>((*bytes)[0]);
    quality += p.low ? 'l' : 'h';
    CHECK(icons.find(p.number) == &p);
  }
  CHECK(read == "gbea");  // 0, 7, 12 and 30, of which 30 is there twice: the first counts
  CHECK(quality == "lhlh");
  // For a small picture the low quality first, and the high one where that is missing.
  std::string lowly;
  for (const std::uint32_t number : {0u, 7u, 12u, 30u}) {
    const Icons::Place* const place = icons.find_low(number);
    REQUIRE(place != nullptr);
    const auto bytes = icons.read(files, *place);
    REQUIRE(bytes);
    lowly += static_cast<char>((*bytes)[0]);
    CHECK(place->number == number);
    CHECK(place->low == (number != 30));
  }
  CHECK(lowly == "gfea");
  CHECK(icons.find_low(8) == nullptr);
  CHECK(icons.find(8) == nullptr);
  CHECK(icons.find(31) == nullptr);
  CHECK(icons.before(0) == std::nullopt);
  CHECK(icons.after(0) == 7);
  CHECK(icons.before(7) == 0);
  CHECK(icons.after(8) == 12);
  CHECK(icons.before(12) == 7);
  CHECK(icons.after(30) == std::nullopt);
  CHECK(icons.before(0xffff'ffff) == 30);
  CHECK(icons.after(0xffff'ffff) == std::nullopt);
  CHECK(icons.read(files, {1, 2, 0, false}).error().kind == FaultKind::NotFound);
  CHECK(icons.read(files, {1, 0, 4, false}).error().kind == FaultKind::NotFound);
}

TEST_CASE("icons: one quality alone, none, and one that can't be read") {
  const auto [list, bytes] = binder({{3, 'a'}});
  Game low;
  const GameFiles only_low = low.open({{icons_path(2, false), list}, {icons_path(2, true), bytes}});
  const auto icons = Icons::open(only_low);
  REQUIRE(icons);
  REQUIRE(icons->places().size() == 1);
  CHECK(icons->places().front().low);
  CHECK(icons->read(only_low, icons->places().front()));
  REQUIRE(icons->find_low(3) != nullptr);
  CHECK(icons->find_low(3)->low);

  Game none;
  CHECK(Icons::open(none.open({{"/menu/other", bytes}})).error().kind == FaultKind::NotFound);
  Game half;  // its list alone
  CHECK(Icons::open(half.open({{icons_path(0, false), list}})).error().kind == FaultKind::NotFound);
  Game broken;  // the other's being whole doesn't hide it
  CHECK(Icons::open(broken.open({{icons_path(0, false), Bytes(80)}, {icons_path(0, true), bytes},
                                 {icons_path(2, false), list}, {icons_path(2, true), bytes}})).error().kind ==
        FaultKind::Malformed);
  const auto [no_icon, no_icon_bytes] = binder({{-1, 'a'}});
  Game empty;
  const auto nothing = Icons::open(empty.open({{icons_path(0, false), no_icon}, {icons_path(0, true), no_icon_bytes}}));
  REQUIRE(nothing);
  CHECK(nothing->places().empty());
  CHECK(nothing->before(5) == std::nullopt);
  CHECK(nothing->after(5) == std::nullopt);
  CHECK(nothing->find(5) == nullptr);
}
