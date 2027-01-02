// "Buy" on our own screen in one go (purchase.hpp; O286's note of 2027-01-01). The goods are made up.
#include <doctest.h>

#include <array>
#include <string>
#include <vector>

#include "en/core/purchase.hpp"
#include "en/proto/ui.hpp"

using namespace en;
using namespace en::core;
using Note = BuyNote::What;

namespace {

constexpr proto::ChrHandle kSmith{0x77};
constexpr std::array kEnds{BuyEnd::Bought,  BuyEnd::Shown,  BuyEnd::Gone,    BuyEnd::Slow, BuyEnd::Unsure,
                           BuyEnd::Differs, BuyEnd::Player, BuyEnd::Refused, BuyEnd::Asks, BuyEnd::Nothing,
                           BuyEnd::Untold,  BuyEnd::Wrong};

struct Counter {
  Purchase p;
  Mono t = 1'000;
  std::vector<BuyGood> asked;
  std::vector<std::string> said;
  std::vector<BuyNote> notes;

  explicit Counter(bool selling = false) : p(selling) { p.wares({{7, 400}, {8, 90'000}, {9, 0}}); }
  void step(Mono ms = 100) {
    t += ms;
    Purchase::Out o = p.step(t);
    if (o.buy) asked.push_back(*o.buy);
    if (o.notice) said.push_back(*o.notice);
    notes.insert(notes.end(), o.notes.begin(), o.notes.end());
  }
  bool want(std::uint32_t ware, std::uint32_t runes = 500) { return p.want(kSmith, ware, runes, t); }
};

}  // namespace

TEST_CASE("a purchase: the shell is asked once, after the way in, and its answer is told") {
  Counter c;
  CHECK(c.want(7));
  c.step();
  c.step(3'000);
  CHECK(c.asked.empty());
  c.p.led(true);
  c.step();
  c.step();
  CHECK(c.asked == std::vector<BuyGood>{{kSmith, 7, 400, false, 1}});
  CHECK(c.said.empty());
  CHECK_FALSE(c.want(7));  // one at a time
  c.p.over({kSmith, 8, 90'000, false, 1}, BuyEnd::Bought, c.t);  // another's answer
  c.p.over({kSmith, 7, 400, false, 0}, BuyEnd::Wrong, c.t);      // and one to an earlier order of the same
  c.step();
  CHECK(c.p.busy());
  c.p.over(c.asked.at(0), BuyEnd::Bought, c.t);
  c.step();
  CHECK_FALSE(c.p.busy());
  CHECK(c.said == std::vector<std::string>{"Bought, for 400 runes."});
  CHECK(c.notes == std::vector<BuyNote>{{Note::Asked, 3'200}, {Note::Over, 3'400, BuyEnd::Bought}});
  CHECK(c.want(7));
}

TEST_CASE("a purchase: looked at before any key") {
  Counter c;
  CHECK_FALSE(c.want(7, 399));
  CHECK_FALSE(c.p.busy());
  c.step();
  CHECK(c.want(7, 400));
  c.p.clear();
  CHECK_FALSE(c.want(6));
  c.step();
  CHECK(c.want(9));  // not for runes: the shop opens, and that is all
  CHECK_FALSE(c.p.busy());
  c.step();
  CHECK(c.said == std::vector<std::string>{"You need 1 more rune for it.", "It isn't for sale any more.",
                                           "This one isn't paid for in runes: buy it in the shop yourself."});
  c.p.led(true);
  c.step();
  CHECK(c.asked.empty());
  c.p.wares({});
  CHECK_FALSE(c.want(7));
}

TEST_CASE("a purchase: a way in that led nowhere takes it along, and says why itself") {
  Counter c;
  CHECK(c.want(7));
  c.p.led(false);
  c.step();
  CHECK_FALSE(c.p.busy());
  CHECK(c.said.empty());
  CHECK(c.asked.empty());
}

TEST_CASE("a purchase: no answer is never taken for a no") {
  Counter c;
  CHECK(c.want(7));
  c.step(Purchase::kMostMs - 1);  // a long greeting first
  c.p.led(true);
  c.step();
  REQUIRE(c.asked.size() == 1);
  c.step(Purchase::kAnswerMs - 1);  // it may still be at it
  CHECK(c.said.empty());
  CHECK(c.p.busy());
  c.step(1);
  REQUIRE(c.said.size() == 1);
  CHECK(c.said[0].find("can't tell whether it was bought") != std::string::npos);
  c.p.over(c.asked.at(0), BuyEnd::Bought, c.t);  // too late
  c.step();
  CHECK(c.said.size() == 1);
  // Before the shop was open nothing can have been bought.
  CHECK(c.want(7));
  c.step(Purchase::kMostMs);
  REQUIRE(c.said.size() == 2);
  CHECK(c.said[1].find("their talk took too long") != std::string::npos);
  CHECK_FALSE(c.p.busy());
  c.p.led(true);  // the shop opens after all: it is the player's own then
  c.step();
  CHECK(c.asked.size() == 1);
}

TEST_CASE("a sale: what isn't told is the player's to sell, and the runes held are no matter") {
  Counter c(true);
  CHECK(c.want(8, 0));  // it brings runes
  CHECK(c.p.busy());
  c.p.led(true);
  c.step();
  CHECK(c.asked == std::vector<BuyGood>{{kSmith, 8, 90'000, true, 1}});
  c.p.over(c.asked.at(0), BuyEnd::Bought, c.t);
  c.step();
  for (const std::uint32_t no : {6u, 9u}) {  // not to be sold for them, or without a sum
    CHECK(c.want(no));
    CHECK_FALSE(c.p.busy());
    c.step();
  }
  REQUIRE(c.said.size() == 3);
  CHECK(c.said[0] == "Sold, for 90000 runes.");
  CHECK(c.said[1] == c.said[2]);
  CHECK(c.said[1].size() <= proto::kToastMaxBytes);
  CHECK(c.notes == std::vector<BuyNote>{{Note::Asked, 100, std::nullopt, true},
                                        {Note::Over, 100, BuyEnd::Bought, true},
                                        {Note::ByHand, 0, std::nullopt, true},
                                        {Note::ByHand, 0, std::nullopt, true}});
}

TEST_CASE("a purchase or a sale: every end has its words, and two of them shut it until the next start") {
  bool selling = false;
  SUBCASE("bought") {}
  SUBCASE("sold") { selling = true; }
  std::vector<std::string> all;
  for (const BuyEnd end : kEnds) {
    CAPTURE(to_string(end));
    Counter c(selling);
    CHECK(c.want(7));
    c.p.led(true);
    c.step();
    c.p.over(c.asked.at(0), end, c.t);
    c.step();
    REQUIRE(c.said.size() == 1);
    CHECK_FALSE(c.said[0].empty());
    CHECK(c.said[0].size() <= proto::kToastMaxBytes);
    CHECK(std::find(all.begin(), all.end(), c.said[0]) == all.end());
    all.push_back(c.said[0]);
    const bool shut = end == BuyEnd::Wrong || end == BuyEnd::Differs;
    CHECK(c.p.shut() == shut);
    CHECK(c.want(7));  // the way into the shop is there in either case
    CHECK(c.p.busy() == !shut);
    c.p.clear();
    CHECK(c.p.shut() == shut);  // another world is no new start
    // "Nothing was bought" is said only where nothing was chosen, or where the runes, or the things, say so.
    const bool nothing = c.said[0].find(selling ? "othing was sold" : "othing was bought") != std::string::npos;
    CHECK(c.said[0].find(selling ? "bought" : "sold") == std::string::npos);
    CHECK(nothing == (end == BuyEnd::Slow || end == BuyEnd::Unsure || end == BuyEnd::Differs || end == BuyEnd::Refused ||
                      end == BuyEnd::Nothing));
  }
}
