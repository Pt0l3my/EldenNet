// The caller's side of held rows and the thread's (rows_post.hpp), over the made-up list, and how seldom the system is
// asked about the stretch of memory that they lie in.
#include "en/ledger/rows_post.hpp"

#include <map>
#include <random>

#include "made_up_list.hpp"

namespace {

using namespace made_up;
using At = RowNow::At;

// The made-up memory as one stretch, as the game's list is, with every question to the system counted.
struct Stretch final : Memory {
  Game& g;
  int asked = 0;
  bool there = true;
  explicit Stretch(Game& game) noexcept : g(game) {}
  bool plain(std::uint64_t address, std::uint32_t size) noexcept override {
    ++asked;
    return there && g.plain(address, size);
  }
  bool plain_around(std::uint64_t address, std::uint32_t size, std::uint64_t& from, std::uint64_t& to) noexcept override {
    from = kData;
    to = kData + 0x10000;
    return plain(address, size);
  }
  bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept override {
    return there && g.read(address, size, value);
  }
  bool write(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept override {
    return there && g.write(address, size, value);
  }
};

struct Fix : List {
  Stretch memory{g};
  RowsPost post;
  RowsWork work{memory};
  Fix() { REQUIRE(post.give({kLong, kShort})); }
  // One step of the thread's. False: no order is left.
  bool step(bool heard = true) {
    if (heard) post.heard(now);
    const RowsPost::Outcome o = work.step(post.orders(), now);
    post.give_back(o);
    return o.more;
  }
  void run(std::uint64_t ms, bool heard = true) {
    for (std::uint64_t i = 0; i < ms; i += 25) {
      now += 25 * kMs;
      while (step(heard)) {
      }
    }
  }
};

TEST_CASE("rows post: a row is asked for at once, held once the thread has written it, and only then told so") {
  Fix f;
  const RowPlace r = f.row(1), q = f.row(2);
  const std::int32_t a = f.post.hold(r, kLong), b = f.post.hold(q, kShort);
  REQUIRE(a >= 0);
  REQUIRE(b >= 0);
  CHECK(a != b);
  CHECK(f.g.wrote.empty());
  CHECK(f.memory.asked == 0);  // the caller touches nothing
  CHECK(f.post.row(a).at == At::Asked);
  CHECK(f.step());  // one a step: what came of the first is told before the second's writes
  CHECK(f.post.row(a).at == At::Held);
  CHECK(f.post.row(a).sound == kLong);
  CHECK(f.post.row(b).at == At::Asked);
  CHECK(f.hidden(r, kLong));
  CHECK(f.as_made(q));
  CHECK(f.step());
  CHECK_FALSE(f.step());
  CHECK(f.hidden(q, kShort));
  CHECK(f.post.outcome().held == 2);

  CHECK(f.post.change(a, kShort) == 0);
  CHECK(f.post.row(a).sound == kLong);  // still
  CHECK(f.post.row(a).busy != 0);
  f.run(25);
  CHECK(f.post.row(a).sound == kShort);
  CHECK(f.post.row(a).busy == 0);
  CHECK(f.hidden(r, kShort));

  f.post.let_go(a);
  CHECK(f.post.row(a).at == At::Gone);
  const std::int32_t c = f.post.hold(r, kLong);  // the same row anew, before the thread has looked
  REQUIRE(c >= 0);
  CHECK(c != a);
  CHECK(f.post.change(a, kShort) == no(No::Unknown));
  f.post.let_go(a);  // a number of before lets nothing go
  f.run(25);
  CHECK(f.post.row(c).at == At::Held);
  CHECK(f.hidden(r, kLong));
  f.post.let_go_all();
  f.run(25);
  CHECK(f.as_made(r));
  CHECK(f.as_made(q));
  CHECK(f.post.outcome().held == 0);
  CHECK(f.post.outcome().count == 3);
  CHECK(f.post.outcome().ended[static_cast<std::size_t>(End::Back)] == 12);
}

TEST_CASE("rows post: the sounds are given once and first, and no other sound is taken") {
  List l;
  RowsPost post;
  CHECK(post.hold(l.row(1), kLong) == no(No::Unknown));  // none given yet
  CHECK_FALSE(post.give({0, kShort}));
  CHECK_FALSE(post.give({kMostSound + 1, 0}));
  CHECK(post.give({kLong, 0}));
  CHECK_FALSE(post.give({kLong, kShort}));
  CHECK(post.hold(l.row(1), kShort) == no(No::Unknown));
  CHECK(post.hold(l.row(1), 0) == no(No::Unknown));
  const std::int32_t a = post.hold(l.row(1), kLong);
  REQUIRE(a >= 0);
  CHECK(post.change(a, 0) == no(No::Unknown));
  CHECK(post.change(a, 400010) == no(No::Unknown));
}

TEST_CASE("rows post: a row that can't be held, one that the game takes back, and a sound that doesn't go in") {
  Fix f;
  const RowPlace r = f.row(1), q = f.row(2);
  f.g.refuses = r.text.at;
  const std::int32_t a = f.post.hold(r, kLong), b = f.post.hold(q, kLong);
  f.run(25);
  CHECK(f.post.row(a).at == At::Gone);
  CHECK(f.as_made(r));
  CHECK(f.post.row(b).at == At::Held);
  f.g.refuses = q.voice_other.at;
  CHECK(f.post.change(b, kShort) == 0);
  f.run(25);
  CHECK(f.post.row(b).at == At::Held);
  CHECK(f.post.row(b).busy == 0);
  CHECK(f.post.row(b).sound == kLong);  // as before
  CHECK(f.hidden(q, kLong));
  f.g.refuses = 0;
  f.g.at[q.text.at] = 777;  // the game's own word
  f.run(100);
  CHECK(f.post.row(b).at == At::Gone);
  CHECK(f.g.at[q.text.at] == 777);
  CHECK(f.g.at[q.voice.at] == q.voice.is);
}

TEST_CASE("rows post: a second without the caller, or the stop, lets every row go") {
  Fix f;
  const RowPlace r = f.row(1);
  const std::int32_t a = f.post.hold(r, kLong);
  f.run(5'000);
  CHECK(f.hidden(r, kLong));
  SUBCASE("nobody calls") {
    f.run(1'100, false);
    CHECK(f.as_made(r));
    CHECK(f.post.row(a).at == At::Gone);
    const std::int32_t b = f.post.hold(r, kLong);  // somebody is there again
    f.run(25);
    CHECK(f.post.row(b).at == At::Held);
  }
  SUBCASE("the stop") {
    f.post.stop();
    CHECK(f.post.stopped());
    CHECK(f.post.row(a).at == At::Gone);
    CHECK(f.post.hold(f.row(2), kLong) == no(No::Stopped));
    f.run(25);
    CHECK(f.as_made(r));
  }
}

TEST_CASE("rows post: the system is asked four times a second at most, and the word ends with a read that fails") {
  Fix f;
  std::vector<std::int32_t> ids;
  for (std::uint32_t n = 0; n < 16; ++n) ids.push_back(f.post.hold(f.row(n), n % 2 == 0 ? kLong : kShort));
  f.run(25);
  CHECK(f.memory.asked == 1);  // for 64 places
  f.run(10'000);
  CHECK(f.memory.asked <= 41);
  CHECK(f.memory.asked >= 30);
  for (const std::int32_t id : ids) REQUIRE(f.post.row(id).at == At::Held);
  f.memory.there = false;  // the game let the memory go
  const std::size_t wrote = f.g.wrote.size();
  f.run(100);
  for (const std::int32_t id : ids) CHECK(f.post.row(id).at == At::Gone);
  CHECK(f.g.wrote.size() == wrote);
}

TEST_CASE("rows post: any orders at any time: what is told as held is what stands there, and nothing is left behind") {
  std::mt19937 rng(20270101);
  const auto roll = [&](std::uint32_t n) { return static_cast<std::uint32_t>(rng() % n); };
  std::uint64_t told_held = 0;
  for (int round = 0; round < 300; ++round) {
    Fix f;
    std::map<std::uint32_t, std::int32_t> ids;  // the caller's, by row
    for (int i = 0; i < 300; ++i) {
      const std::uint32_t n = roll(40);
      const auto at = ids.find(n);
      switch (roll(8)) {
        case 0:
        case 1:
        case 2:
          if (at == ids.end()) {
            const std::int32_t id = f.post.hold(f.row(n), roll(2) == 0 ? kLong : kShort);
            if (id >= 0) ids[n] = id;
            else REQUIRE(ids.size() == RowsPost::kMost);
          }
          break;
        case 3:
          if (at != ids.end()) (void)f.post.change(at->second, roll(2) == 0 ? kLong : kShort);
          break;
        case 4:
          if (at != ids.end()) {
            f.post.let_go(at->second);
            ids.erase(at);
          }
          break;
        default:
          f.now += roll(60) * kMs;
          if (const RowPlace r = f.row(roll(40)); roll(4) == 0 && f.as_made(r)) f.g.refuses = r.voice.at;
          (void)f.step();
          f.g.refuses = 0;
          break;
      }
      std::erase_if(ids, [&](const auto& e) { return f.post.row(e.second).at == At::Gone; });
      for (const auto& [row, id] : ids) {
        const RowNow is = f.post.row(id);
        if (is.at != At::Held) continue;
        REQUIRE(f.hidden(f.row(row), is.sound));
        ++told_held;
      }
    }
    f.run(25);
    for (std::uint32_t n = 0; n < 40; ++n) {
      const auto at = ids.find(n);
      const RowNow is = at != ids.end() ? f.post.row(at->second) : RowNow{};
      REQUIRE(is.at != At::Asked);
      REQUIRE(is.busy == 0);
      if (is.at == At::Held) REQUIRE(f.hidden(f.row(n), is.sound));
      else REQUIRE(f.as_made(f.row(n)));
    }
    f.post.let_go_all();
    f.run(25);
    for (std::uint32_t n = 0; n < 40; ++n) REQUIRE(f.as_made(f.row(n)));
  }
  CHECK(told_held > 100'000);
}

}  // namespace
