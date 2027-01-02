// What came of one piece sold for the player (sale.hpp), against a bag of our own; and the places on the game's page.
#include <doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <random>
#include <vector>

#include "en/shell/sale.hpp"

using namespace en;
using namespace en::shell;

namespace {

constexpr proto::WareThing kBerry{proto::ItemKind::Goods, 820};
constexpr proto::WareThing kStone{proto::ItemKind::Goods, 10100};
constexpr proto::WareThing kSword{proto::ItemKind::Weapon, 820};  // the berry's number, and another kind
constexpr proto::WareThing kFound{proto::ItemKind::Goods, 5'000};

Carried thing(const proto::WareThing& ware, std::uint32_t one, std::uint32_t many) {
  Carried c;
  c.ware = ware;
  c.one = one;
  c.many = many;
  return c;
}

std::vector<Carried> bag() { return {thing(kSword, 1, 1), thing(kBerry, 2, 5), thing(kStone, 3, 2)}; }

// A sale of one berry for 100, with 1,000 runes before, whose last choice is at 10'000.
struct Sale {
  SaleProof proof;
  Sale() {
    REQUIRE(proof.begin(bag(), kBerry, 100, 1'000));
    proof.chosen(10'000);
  }
  std::optional<SaleEnd> list(const std::vector<Carried>& now, std::uint64_t begun, std::optional<std::uint32_t> runes) {
    return proof.list(now, begun, runes, begun + 30);
  }
};

}  // namespace

TEST_CASE("a sale: one piece fewer in the list and the sum in the purse, and it is sold") {
  Sale s;
  CHECK_FALSE(s.proof.tick(1'000, 10'050));
  CHECK_FALSE(s.list(bag(), 10'100, 1'000));  // not yet
  std::vector<Carried> now = bag();
  now[1].many = 4;
  SUBCASE("at once") { CHECK(s.list(now, 10'200, 1'100) == SaleEnd::Sold); }
  SUBCASE("with the runes a look later") {
    CHECK_FALSE(s.list(now, 10'200, 1'000));
    CHECK(s.proof.tick(1'100, 10'300) == SaleEnd::Sold);
  }
  SUBCASE("with the runes of something that died meanwhile") { CHECK(s.list(now, 10'200, 1'731) == SaleEnd::Sold); }
  SUBCASE("with a new number of its own, at another place, and something found beside it") {
    now = {thing(kStone, 3, 2), thing(kSword, 1, 1), thing(kBerry, 9, 4), thing({proto::ItemKind::Goods, 7}, 10, 1)};
    CHECK(s.list(now, 10'200, 1'100) == SaleEnd::Sold);
  }
  SUBCASE("and where the runes can't be read, the list has said it all the same") {
    CHECK_FALSE(s.list(now, 10'200, std::nullopt));
    CHECK(s.proof.tick(std::nullopt, 12'000) == SaleEnd::Sold);
  }
  CHECK_FALSE(s.proof.busy());
  CHECK_FALSE(s.proof.spoiled());
}

TEST_CASE("a sale: the runes alone prove nothing") {
  Sale s;
  CHECK_FALSE(s.proof.tick(1'100, 10'100));  // the very sum, of something that died near by
  CHECK_FALSE(s.list(bag(), 10'600, 1'100));
  CHECK(s.proof.tick(1'100, 12'000) == SaleEnd::Nothing);
  CHECK_FALSE(s.proof.spoiled());
}

TEST_CASE("a sale: what went wrong ends it for this run of the game") {
  Sale s;
  std::vector<Carried> now = bag();
  SUBCASE("another thing went") { now[2].many = 1; }
  SUBCASE("one that there was one of") { now.erase(now.begin()); }
  SUBCASE("two pieces went") { now[1].many = 3; }
  SUBCASE("all of it went") { now.erase(now.begin() + 1); }
  SUBCASE("another went beside it") {
    now[1].many = 4;
    now[2].many = 1;
  }
  CHECK_FALSE(s.list(now, 10'200, 1'100));  // one look decides nothing
  CHECK(s.list(now, 10'300, 1'100) == SaleEnd::Wrong);
  CHECK(s.proof.spoiled());
  CHECK_FALSE(s.proof.begin(bag(), kBerry, 100, 1'000));
}

TEST_CASE("a sale: a wrong look that the next doesn't say again is none") {
  Sale s;
  std::vector<Carried> now = bag();
  now[2].many = 1;
  CHECK_FALSE(s.list(now, 10'200, 1'100));
  now = bag();
  now[1].many = 4;
  CHECK(s.list(now, 10'300, 1'100) == SaleEnd::Sold);
}

TEST_CASE("a sale: too few runes for it") {
  Sale s;
  std::vector<Carried> now = bag();
  now[1].many = 4;
  CHECK_FALSE(s.list(now, 10'200, 1'099));
  CHECK_FALSE(s.proof.tick(900, 11'999));
  CHECK(s.proof.tick(1'099, 12'000) == SaleEnd::Short);
  CHECK(s.proof.spoiled());
}

TEST_CASE("a sale: a list from before the choice, or from right after it, says nothing of it") {
  Sale s;
  SUBCASE("before") { CHECK_FALSE(s.list(bag(), 9'990, 1'000)); }
  SUBCASE("before, and one fewer by then, which was no sale of ours") {
    std::vector<Carried> now = bag();
    now[1].many = 4;
    CHECK_FALSE(s.list(now, 9'999, 1'100));
  }
  SUBCASE("right after") { CHECK_FALSE(s.list(bag(), 10'499, 1'000)); }
  SUBCASE("none at all") {}
  CHECK(s.proof.tick(1'000, 12'000) == SaleEnd::Untold);
  CHECK_FALSE(s.proof.spoiled());
}

TEST_CASE("a sale: what isn't begun") {
  SaleProof p;
  std::vector<Carried> all = bag();
  CHECK_FALSE(p.begin(all, kSword, 100, 1'000));                       // one alone
  CHECK_FALSE(p.begin(all, kBerry, 0, 1'000));                         // no sum
  CHECK_FALSE(p.begin(all, {proto::ItemKind::Goods, 4}, 100, 1'000));  // not there
  all.push_back(thing(kBerry, 4, 2));
  CHECK_FALSE(p.begin(all, kBerry, 100, 1'000));                       // there twice
  CHECK_FALSE(p.busy());
  p.chosen(5);
  CHECK_FALSE(p.tick(1'000, 100'000));
  REQUIRE(p.begin(bag(), kBerry, 100, 1'000));
  CHECK_FALSE(p.begin(bag(), kStone, 100, 1'000));  // one at a time
  CHECK_FALSE(p.tick(1'100, 100'000));              // nothing is over before the choice
  p.stop();
  CHECK_FALSE(p.busy());
  CHECK(p.begin(bag(), kStone, 100, 1'000));
}

// Bags, sales and mishaps by chance: what is told is what was done to the bag, whatever else dies, is found or moves
// about meanwhile.
TEST_CASE("a sale: told as what it was, in 20'000 courses by chance") {
  enum class Done { Nothing, Right, Another, Two };
  std::mt19937 rng(20270101);
  const auto any = [&](std::uint32_t lo, std::uint32_t hi) {
    return std::uniform_int_distribution<std::uint32_t>(lo, hi)(rng);
  };
  std::size_t told[4] = {};
  for (int course = 0; course < 20'000; ++course) {
    std::vector<Carried> all;
    const std::uint32_t things = any(2, 12);
    for (std::uint32_t i = 0; i < things; ++i) {
      all.push_back(thing({static_cast<proto::ItemKind>(any(0, 4)), i * 10}, i + 1, any(1, 4)));
    }
    Carried& ours = all[any(0, things - 1)];
    ours.many = any(2, 9);
    const proto::WareThing ware = ours.ware;
    std::uint32_t runes = any(0, 5'000);
    SaleProof p;
    REQUIRE(p.begin(all, ware, 50, runes));
    p.chosen(1'000);
    const Done done = static_cast<Done>(any(0, 3));
    const std::uint64_t when = 1'000 + any(0, 12) * 100, paid = when + any(0, 3) * 100;
    std::optional<SaleEnd> end;
    for (std::uint64_t t = 1'000; !end; t += 100) {
      REQUIRE(t <= 3'000);  // it always comes to an end
      if (t == when && done != Done::Nothing) {
        std::vector<Carried*> others;
        for (Carried& c : all) {
          if (c.ware != ware && c.ware.number != kFound.number) others.push_back(&c);
        }
        for (Carried& c : all) {
          if (c.ware == ware && done != Done::Another) c.many -= done == Done::Two ? 2 : 1;
        }
        if (done == Done::Another) --others[any(0, static_cast<std::uint32_t>(others.size()) - 1)]->many;
      }
      if (t == paid && done != Done::Nothing) runes += done == Done::Two ? 100 : 50;
      if (any(0, 9) == 0) runes += any(1, 90);                                            // something died
      if (any(0, 19) == 0) all.push_back(thing(kFound, 99, 1));  // something was found
      std::vector<Carried> seen;
      std::ranges::copy_if(all, std::back_inserter(seen), [](const Carried& c) { return c.many != 0; });
      std::ranges::shuffle(seen, rng);
      end = t >= when || any(0, 2) != 0 ? p.list(seen, t, runes, t + 20) : p.tick(runes, t + 20);
    }
    const SaleEnd right = done == Done::Nothing ? SaleEnd::Nothing : done == Done::Right ? SaleEnd::Sold : SaleEnd::Wrong;
    REQUIRE(*end == right);
    ++told[static_cast<std::size_t>(done)];
  }
  for (const std::size_t n : told) CHECK(n > 4'000);
}

TEST_CASE("the page for selling: each sort begins a row of its own, and the empty places are places") {
  using V = std::vector<std::uint32_t>;
  const V numbers{71, 72, 73, 74, 75, 76, 77, 78, 79}, sorts{10, 10, 20, 20, 20, 20, 20, 20, 30};
  const PagePlaces p = page_places(numbers, sorts, 5);
  CHECK(p.of == V{0, 1, 5, 6, 7, 8, 9, 10, 15});
  // The third place is an empty one, as in round 74.
  CHECK(p.numbers == V{71, 72, 0, 0, 0, 73, 74, 75, 76, 77, 78, 0, 0, 0, 0, 79});
  // A row that is full ends by itself, and a page of one sort is as the page for buying.
  CHECK(page_places(V{1, 2, 3, 4, 5, 6}, V{1, 1, 1, 1, 1, 2}, 5).numbers == V{1, 2, 3, 4, 5, 6});
  CHECK(page_places(V{1, 2, 3, 4, 5, 6}, V(6, 3), 5).of == V{0, 1, 2, 3, 4, 5});
  CHECK(page_places({}, {}, 5).numbers.empty());
  CHECK(page_places(numbers, sorts, 0).of.empty());
  CHECK(page_places(numbers, V(3, 1), 5).of.empty());
}
