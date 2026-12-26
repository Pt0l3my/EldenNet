// The great fights' turn in the shipped catalogue (`turn.`, docs/proposals/0013-devkit-reader.md §22): each is of a great
// foe's fight whose fall is known, and reads as a flag that the game takes back.
#include <doctest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

#include "en/core/knowledge.hpp"
#include "../test_files.hpp"

using namespace en;
using namespace en::core;

TEST_CASE("the great fights' turn: each has the name of its foe's fall, and a number of its own") {
  constexpr std::string_view kTurn = "turn.";
  const auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  const auto k = Knowledge::build(*pack);
  REQUIRE(k.has_value());
  const Catalogue& all = k->catalogue();
  std::size_t turns = 0;
  for (const CatalogueFlag& f : all.flags) {
    if (!f.alias.starts_with(kTurn)) continue;
    CAPTURE(f.alias);
    ++turns;
    const auto fall = all.find("boss." + f.alias.substr(kTurn.size()));
    REQUIRE(fall.has_value());
    const CatalogueFlag& foe = all.flags[*fall];
    CHECK(foe.outcome);
    CHECK(foe.id != 0);
    CHECK(f.id != 0);
    CHECK_FALSE(f.outcome);         // the next try begins without it
    CHECK(f.spoiler == foe.spoiler);  // who knows of the foe may know that the fight has turned
    CHECK(f.dlc == foe.dlc);
    CHECK(f.match.empty());
    CHECK(f.proved_by.empty());
    CHECK(std::ranges::count(all.flags, f.id, &CatalogueFlag::id) == 1);
  }
  CHECK(turns > 20);
}
