// Which of the game's own lines are hidden, and with which silence (hushed.hpp; O267, O279): a hand of the tests' own
// that keeps what it was told, refuses, loses and stops. Every number is invented.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <random>
#include <set>
#include <vector>

#include "en/shell/hushed.hpp"

using namespace en;
using namespace en::shell;

namespace {

using Ids = std::vector<std::uint32_t>;

// What is asked for is written by `write`, as the file's own thread does it: here at the end of every step, or later.
struct Hand final : RowHand {
  struct Row {
    std::uint32_t line = 0, sound = 0;
    Now now{Now::At::Asked, 0, false};
  };
  std::map<std::int32_t, Row> rows;  // asked for, held, or gone by themselves
  std::set<std::uint32_t> refuses;
  std::set<std::uint32_t> back;      // let go, and not written back yet
  std::int32_t next = 0;
  int holds = 0, changes = 0, heards = 0;
  bool stop = false, late = false, stuck = false;  // `late`: it writes when the test says so; `stuck`: no other sound

  void write() {
    back.clear();
    for (auto& [id, r] : rows) {
      if (r.now.at == Now::At::Asked) r.now = refuses.contains(r.line) ? Now{} : Now{Now::At::Held, r.sound, false};
      if (r.now.at != Now::At::Held || !r.now.busy) continue;
      r.now.busy = false;
      if (!stuck) r.now.sound = r.sound;
    }
  }
  std::int32_t hold(std::uint32_t line, std::uint32_t sound) noexcept override {
    ++holds;
    if (stop) return -1;
    for (const auto& [id, r] : rows) REQUIRE(r.line != line);  // never twice
    rows[next].line = line;
    rows[next].sound = sound;
    return next++;
  }
  void change(std::int32_t id, std::uint32_t sound) noexcept override {
    Row& r = rows.at(id);
    ++changes;
    r.sound = sound;
    r.now.busy = r.now.at == Now::At::Held;
  }
  void let_go(std::int32_t id) noexcept override {
    const auto at = rows.find(id);
    REQUIRE(at != rows.end());
    if (at->second.now.at == Now::At::Held) back.insert(at->second.line);
    rows.erase(at);
  }
  Now now(std::int32_t id) noexcept override {
    const Now is = rows.at(id).now;
    if (is.at == Now::At::Gone) rows.erase(id);  // over, and never asked for again
    return is;
  }
  void heard() noexcept override { ++heards; }
  bool stopped() noexcept override { return stop; }

  [[nodiscard]] std::map<std::uint32_t, std::uint32_t> written() const {
    std::map<std::uint32_t, std::uint32_t> out;
    for (const auto& [id, r] : rows) {
      if (r.now.at == Now::At::Held) out[r.line] = r.now.sound;
    }
    return out;
  }
};

// A look, the file's writes behind it, and the look that hears of them. True when either had something new to tell.
bool twice(Hushed& h, Hand& hand, std::uint32_t said, std::uint64_t now) {
  const bool first = h.step(said, now);
  hand.write();
  return h.step(said, now) || first;
}

using Written = std::map<std::uint32_t, std::uint32_t>;
using Sounds = std::vector<SilentSound>;

}  // namespace

TEST_CASE("the game's lines are hidden with the silence that the core names, and go back with its word") {
  Hand hand;
  Hushed h(hand);
  const std::vector<core::Hush> list = {{41, 1'000}, {42, 5'000}};
  h.want(list, 100);
  CHECK_FALSE(twice(h, hand, 0, 100));  // no silent sound is known: nothing is hidden
  CHECK(hand.holds == 0);
  CHECK(now_of(h.told()) == core::HushNow{});
  h.sounds(Sounds{{900'001, 5'000}, {0, 700}, {900'002, 1'000}, {900'003, 5'000}, {900'004, 300}});
  CHECK(twice(h, hand, 0, 200));
  CHECK(hand.written() == Written{{41, 900'002}, {42, 900'001}});
  CHECK(now_of(h.told()) == core::HushNow{{5'000, 1'000}, {41, 42}});
  h.want(list, 300);
  CHECK_FALSE(twice(h, hand, 0, 300));
  CHECK(hand.changes == 0);
  // Longer than was thought: the line that is said keeps what it has, the other is changed.
  h.want(std::vector<core::Hush>{{41, 5'000}, {42, 1'000}}, 400);
  CHECK(twice(h, hand, 41, 400));  // for the log's count: the core hears the same again
  CHECK(now_of(h.told()) == core::HushNow{{5'000, 1'000}, {41, 42}});
  CHECK(hand.written() == Written{{41, 900'002}, {42, 900'002}});
  h.want(std::vector<core::Hush>{{42, 1'000}, {43, 1'000}}, 500);
  CHECK(twice(h, hand, 42, 500));
  CHECK(hand.written() == Written{{42, 900'002}, {43, 900'002}});
  h.want(std::vector<core::Hush>{}, 600);
  CHECK(twice(h, hand, 0, 600));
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
  CHECK(twice(h, hand, 0, 1'000));
  CHECK_FALSE(twice(h, hand, 0, 1'999));
  CHECK(hand.rows.size() == 2);
  SUBCASE("no word for a second") {
    CHECK(twice(h, hand, 0, 2'000));
    CHECK(hand.rows.empty());
    CHECK(now_of(h.told()).held.empty());
    CHECK(now_of(h.told()).lengths_ms == Ids{5'000});
  }
  SUBCASE("the hand stops: nothing can be hidden, and the core hears so") {
    hand.stop = true;
    CHECK(twice(h, hand, 0, 1'500));
    CHECK(now_of(h.told()) == core::HushNow{});
  }
  SUBCASE("the world is left") {
    h.leave();
    CHECK(hand.rows.empty());
    CHECK(twice(h, hand, 0, 1'100));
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
  CHECK(twice(h, hand, 41, 100));  // somebody else says it at this moment
  CHECK(now_of(h.told()).held == Ids{42});
  CHECK(h.told().count.late == 1);
  CHECK(h.told().count.refused == 1);
  const int holds = hand.holds;
  h.want(list, 200);
  CHECK_FALSE(twice(h, hand, 41, 200));
  CHECK(hand.holds == holds);  // not at every step
  hand.refuses.clear();
  h.want(list, 700);
  CHECK(twice(h, hand, 0, 700));
  CHECK(now_of(h.told()).held == Ids{41, 42, 43});
  hand.rows.begin()->second.now = {};  // the game put its own number there
  h.want(list, 800);
  CHECK(twice(h, hand, 0, 800));
  CHECK(now_of(h.told()).held == Ids{41, 43});
  CHECK(h.told().count.lost == 1);
}

TEST_CASE("a row counts as hidden once it is written, and never for a line that was begun before we knew of it") {
  Hand hand;
  Hushed h(hand);
  h.sounds(Sounds{{900'001, 5'000}, {900'002, 1'000}});
  const std::vector<core::Hush> list = {{41, 1'000}, {42, 5'000}};
  h.want(list, 100);
  CHECK(h.step(0, 100));  // the two silences
  CHECK(h.told().rows == 0);
  CHECK_FALSE(h.step(0, 116));  // asked for, and not at every step again
  CHECK(hand.holds == 2);
  SUBCASE("begun while it was only asked for") {
    CHECK(h.step(41, 132));
    CHECK(h.told().count.late == 1);
    hand.write();
    CHECK(h.step(41, 148));
    CHECK(now_of(h.told()).held == Ids{42});
    CHECK(hand.written() == Written{{42, 900'001}});
    CHECK(twice(h, hand, 0, 164));  // said to its end: for the next time
    CHECK(now_of(h.told()).held == Ids{41, 42});
  }
  SUBCASE("written, and begun, between two looks") {
    hand.write();
    CHECK(h.step(41, 132));  // nobody can tell which came first
    CHECK(now_of(h.told()).held == Ids{42});
    CHECK(hand.back.contains(41));
    CHECK(h.told().count.late == 1);
    CHECK(h.told().count.held == 1);
  }
  SUBCASE("another silence wanted before the first was written") {
    h.want(std::vector<core::Hush>{{41, 5'000}, {42, 5'000}}, 120);
    (void)twice(h, hand, 0, 132);
    CHECK(hand.written() == Written{{41, 900'001}, {42, 900'001}});
    CHECK(h.told().count.changed == 0);
  }
  SUBCASE("another silence that doesn't go in: the one before stands, and it is tried again later") {
    (void)twice(h, hand, 0, 132);
    hand.stuck = true;
    h.want(std::vector<core::Hush>{{41, 5'000}, {42, 5'000}}, 150);
    for (std::uint64_t at = 150; at < 640; at += 16) (void)twice(h, hand, 0, at);
    CHECK(hand.changes == 1);
    CHECK(now_of(h.told()).held == Ids{41, 42});
    CHECK(hand.written() == Written{{41, 900'002}, {42, 900'001}});
    hand.stuck = false;
    CHECK(twice(h, hand, 0, 660));
    CHECK(hand.changes == 2);
    CHECK(hand.written() == Written{{41, 900'001}, {42, 900'001}});
    CHECK(h.told().count.changed == 1);
  }
}

TEST_CASE("any list at any time: what is told is what is written, and nothing is left behind") {
  std::mt19937 rng(20261227);
  const auto roll = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  for (int round = 0; round < 500; ++round) {
    Hand hand;
    Hushed h(hand);
    h.sounds(Sounds{{900'001, 5'000}, {900'002, 1'000}});
    const std::uint32_t slow = roll(3);  // how often a look comes before the writes are through
    std::uint64_t now = 1'000;
    std::uint32_t was_said = 0;
    for (int i = 0; i < 200; ++i) {
      now += 30 + roll(200);
      if (roll(3) != 0) {
        std::vector<core::Hush> list;
        const std::uint32_t from = 1 + roll(10);
        for (std::uint32_t k = 0, n = roll(24); k < n; ++k) list.push_back({from + k, roll(2) == 0 ? 1'000u : 5'000u});
        h.want(list, now);
      }
      if (roll(6) == 0) hand.refuses = {1 + roll(30), 1 + roll(30)};
      if (roll(12) == 0 && !hand.rows.empty()) hand.rows.begin()->second.now = {};
      if (roll(300) == 0) hand.stop = true;
      const std::uint32_t said = roll(4) == 0 ? was_said : roll(2) == 0 ? 0 : 1 + roll(30);
      const Ids before = now_of(h.told()).held;
      const Written stood = hand.written();
      (void)h.step(said, now);
      const Written after = hand.written();
      REQUIRE(hand.rows.size() <= Hushed::kMostRows);
      const Ids is = now_of(h.told()).held;
      const std::set<std::uint32_t> told(is.begin(), is.end());
      if (!hand.stop) REQUIRE(told.size() == h.told().rows);
      for (const std::uint32_t line : told) REQUIRE(after.contains(line));  // never told before it is written
      if (told.contains(said) && said != was_said) {
        REQUIRE(std::ranges::find(before, said) != before.end());  // of a line begun now: known of before
        REQUIRE(stood.at(said) == after.at(said));
      }
      if (roll(slow + 1) == 0) hand.write();
      was_said = said;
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
  CHECK_FALSE(twice(h, hand, 0, 100));  // the sounds aren't found yet
  o.sounds = {SilentSound{900'001, 5'000}, SilentSound{900'002, 1'000}};
  h.order(o, 200);
  CHECK(twice(h, hand, 0, 200));
  CHECK(hand.written() == Written{{41, 900'002}, {42, 900'001}});
  CHECK(h.told().rows == 2);
  o.on = false;
  h.order(o, 300);
  CHECK(hand.rows.empty());  // not a step later
  CHECK_FALSE(h.busy());
  CHECK(twice(h, hand, 0, 300));
  CHECK(now_of(h.told()) == core::HushNow{{5'000, 1'000}, {}});
  o = {};
  o.on = true;
  o.count = 99;  // more than there is room for in it: read no further than it goes
  h.order(o, 400);
  CHECK_FALSE(h.busy());
}
