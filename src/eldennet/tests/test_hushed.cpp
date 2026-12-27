// Which of the game's own lines are hidden, and with which silence (hushed.hpp; O267, O279): a hand of the tests' own
// that keeps what it was told, refuses, loses and stops. Every number is invented.
#include <doctest.h>

#include <map>
#include <random>
#include <set>
#include <vector>

#include "en/shell/hushed.hpp"

using namespace en;
using namespace en::shell;

namespace {

using Ids = std::vector<std::uint32_t>;

struct Hand final : RowHand {
  struct Row {
    std::uint32_t line = 0, sound = 0;
    bool stands = true;
  };
  std::map<std::int32_t, Row> rows;
  std::set<std::uint32_t> refuses;
  std::int32_t next = 0;
  int holds = 0, changes = 0, heards = 0;
  bool stop = false;

  std::int32_t hold(std::uint32_t line, std::uint32_t sound) noexcept override {
    ++holds;
    if (stop || refuses.count(line) != 0) return -1;
    for (const auto& [id, r] : rows) REQUIRE(r.line != line);  // never twice
    rows[next] = {line, sound, true};
    return next++;
  }
  bool change(std::int32_t id, std::uint32_t sound) noexcept override {
    REQUIRE(rows.count(id) == 1);
    ++changes;
    rows[id].sound = sound;
    return true;
  }
  void let_go(std::int32_t id) noexcept override { REQUIRE(rows.erase(id) == 1); }
  bool stands(std::int32_t id) noexcept override {
    if (rows.at(id).stands) return true;
    rows.erase(id);  // it let go by itself
    return false;
  }
  void heard() noexcept override { ++heards; }
  bool stopped() noexcept override { return stop; }

  [[nodiscard]] std::map<std::uint32_t, std::uint32_t> written() const {
    std::map<std::uint32_t, std::uint32_t> out;
    for (const auto& [id, r] : rows) out[r.line] = r.sound;
    return out;
  }
};

using Written = std::map<std::uint32_t, std::uint32_t>;
using Sounds = std::vector<SilentSound>;

}  // namespace

TEST_CASE("the game's lines are hidden with the silence that the core names, and go back with its word") {
  Hand hand;
  Hushed h(hand);
  const std::vector<core::Hush> list = {{41, 1'000}, {42, 5'000}};
  h.want(list, 100);
  CHECK_FALSE(h.step(0, 100));  // no silent sound is known: nothing is hidden
  CHECK(hand.holds == 0);
  CHECK(now_of(h.told()) == core::HushNow{});
  h.sounds(Sounds{{900'001, 5'000}, {0, 700}, {900'002, 1'000}, {900'003, 5'000}, {900'004, 300}});
  CHECK(h.step(0, 200));
  CHECK(hand.written() == Written{{41, 900'002}, {42, 900'001}});
  CHECK(now_of(h.told()) == core::HushNow{{5'000, 1'000}, {41, 42}});
  h.want(list, 300);
  CHECK_FALSE(h.step(0, 300));
  CHECK(hand.changes == 0);
  // Longer than was thought: the line that is said keeps what it has, the other is changed.
  h.want(std::vector<core::Hush>{{41, 5'000}, {42, 1'000}}, 400);
  CHECK(h.step(41, 400));  // for the log's count: the core hears the same again
  CHECK(now_of(h.told()) == core::HushNow{{5'000, 1'000}, {41, 42}});
  CHECK(hand.written() == Written{{41, 900'002}, {42, 900'002}});
  h.want(std::vector<core::Hush>{{42, 1'000}, {43, 1'000}}, 500);
  CHECK(h.step(42, 500));
  CHECK(hand.written() == Written{{42, 900'002}, {43, 900'002}});
  h.want(std::vector<core::Hush>{}, 600);
  CHECK(h.step(0, 600));
  CHECK(hand.rows.empty());
  CHECK(now_of(h.told()) == core::HushNow{{5'000, 1'000}, {}});
  CHECK(h.told().count.held == 3);
  CHECK(h.told().count.changed == 1);
  CHECK(h.told().count.most == 2);
}

TEST_CASE("everything goes back when no word comes, when the hand stops, and when the world is left") {
  Hand hand;
  Hushed h(hand);
  h.sounds(Sounds{{900'001, 5'000}});
  const std::vector<core::Hush> list = {{41, 5'000}, {42, 5'000}};
  h.want(list, 1'000);
  CHECK(h.step(0, 1'000));
  CHECK_FALSE(h.step(0, 1'999));
  CHECK(hand.rows.size() == 2);
  SUBCASE("no word for a second") {
    CHECK(h.step(0, 2'000));
    CHECK(hand.rows.empty());
    CHECK(now_of(h.told()).held.empty());
    CHECK(now_of(h.told()).lengths_ms == Ids{5'000});
  }
  SUBCASE("the hand stops: nothing can be hidden, and the core hears so") {
    hand.stop = true;
    CHECK(h.step(0, 1'500));
    CHECK(now_of(h.told()) == core::HushNow{});
  }
  SUBCASE("the world is left") {
    h.leave();
    CHECK(hand.rows.empty());
    CHECK(h.step(0, 1'100));
    CHECK(now_of(h.told()).held.empty());
  }
}

TEST_CASE("a line that is being said is never hidden, one refused is tried again later, one lost is told") {
  Hand hand;
  Hushed h(hand);
  h.sounds(Sounds{{900'001, 5'000}, {900'002, 1'000}});
  const std::vector<core::Hush> list = {{41, 1'000}, {42, 1'000}, {43, 1'000}};
  hand.refuses = {43};
  h.want(list, 100);
  CHECK(h.step(41, 100));  // somebody else says it at this moment
  CHECK(now_of(h.told()).held == Ids{42});
  CHECK(h.told().count.late == 1);
  CHECK(h.told().count.refused == 1);
  const int holds = hand.holds;
  h.want(list, 200);
  CHECK_FALSE(h.step(41, 200));
  CHECK(hand.holds == holds);  // not at every step
  hand.refuses.clear();
  h.want(list, 700);
  CHECK(h.step(0, 700));
  CHECK(now_of(h.told()).held == Ids{41, 42, 43});
  hand.rows.begin()->second.stands = false;  // the game put its own number there
  h.want(list, 800);
  CHECK(h.step(0, 800));
  CHECK(now_of(h.told()).held == Ids{41, 43});
  CHECK(h.told().count.lost == 1);
}

TEST_CASE("any list at any time: what is told is what is written, and nothing is left behind") {
  std::mt19937 rng(20261227);
  const auto roll = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  for (int round = 0; round < 500; ++round) {
    Hand hand;
    Hushed h(hand);
    h.sounds(Sounds{{900'001, 5'000}, {900'002, 1'000}});
    std::uint64_t now = 1'000;
    for (int i = 0; i < 200; ++i) {
      now += 30 + roll(200);
      if (roll(3) != 0) {
        std::vector<core::Hush> list;
        const std::uint32_t from = 1 + roll(10);
        for (std::uint32_t k = 0, n = roll(24); k < n; ++k) list.push_back({from + k, roll(2) == 0 ? 1'000u : 5'000u});
        h.want(list, now);
      }
      if (roll(6) == 0) hand.refuses = {1 + roll(30), 1 + roll(30)};
      if (roll(12) == 0 && !hand.rows.empty()) hand.rows.begin()->second.stands = false;
      if (roll(300) == 0) hand.stop = true;
      const std::uint32_t said = roll(2) == 0 ? 0 : 1 + roll(30);
      const Written before = hand.written();
      (void)h.step(said, now);
      const Written after = hand.written();
      REQUIRE(after.size() <= Hushed::kMostRows);
      const Ids is = now_of(h.told()).held;
      const std::set<std::uint32_t> told(is.begin(), is.end());
      for (const auto& [line, sound] : after) REQUIRE(told.count(line) == 1);
      REQUIRE(told.size() == after.size());
      if (const auto at = after.find(said); at != after.end()) {
        REQUIRE(before.count(said) == 1);
        REQUIRE(before.at(said) == at->second);
      }
    }
    h.leave();
    REQUIRE(hand.rows.empty());
  }
}

TEST_CASE("an order of the core's thread and what is told back: the switch off lets everything go at once") {
  Hand hand;
  Hushed h(hand);
  HushOrder o;
  o.on = true;
  o.count = 2;
  o.rows[0] = {41, 1'000};
  o.rows[1] = {42, 5'000};
  h.order(o, 100);
  CHECK(h.busy());
  CHECK_FALSE(h.step(0, 100));  // the sounds aren't found yet
  o.sounds = {SilentSound{900'001, 5'000}, SilentSound{900'002, 1'000}};
  h.order(o, 200);
  CHECK(h.step(0, 200));
  CHECK(hand.written() == Written{{41, 900'002}, {42, 900'001}});
  CHECK(h.told().rows == 2);
  o.on = false;
  h.order(o, 300);
  CHECK(hand.rows.empty());  // not a step later
  CHECK_FALSE(h.busy());
  CHECK(h.step(0, 300));
  CHECK(now_of(h.told()) == core::HushNow{{5'000, 1'000}, {}});
  o = {};
  o.on = true;
  o.count = 99;  // more than there is room for in it: read no further than it goes
  h.order(o, 400);
  CHECK_FALSE(h.busy());
}
