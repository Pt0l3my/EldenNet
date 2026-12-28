// Whole rows held for a talk taken over (O267; rows.hpp), over the made-up list.
#include "en/ledger/rows.hpp"
#include "made_up_list.hpp"

namespace {

using namespace made_up;

struct Fix : List {
  HeldRows held{g};
  Fix() { REQUIRE(held.give({kLong, kShort})); }
  void run(std::uint64_t ms, bool heard = true) {
    for (std::uint64_t i = 0; i < ms; i += 25) {
      now += 25 * kMs;
      if (heard) held.heard(now);
      held.tick(now);
    }
  }
};

TEST_CASE("a row held stands until it is let go, and its number is of that holding alone") {
  Fix f;
  const RowPlace r = f.row(1), q = f.row(2);
  const std::int32_t a = f.held.hold(r, kLong, f.now), b = f.held.hold(q, kShort, f.now);
  REQUIRE(a >= 0);
  REQUIRE(b >= 0);
  CHECK(a != b);
  f.run(3'000);
  CHECK(f.held.stands(a));
  CHECK(f.held.held() == 2);
  CHECK(f.hidden(r, kLong));
  CHECK(f.hidden(q, kShort));
  CHECK(f.held.hold(r, kLong, f.now) == no(No::Full));  // it is held already
  CHECK(f.held.stands(a));
  f.held.let_go(a, f.now);
  CHECK(f.as_made(r));
  CHECK(f.hidden(q, kShort));
  CHECK_FALSE(f.held.stands(a));
  const std::int32_t c = f.held.hold(r, kShort, f.now);
  REQUIRE(c >= 0);
  CHECK(c != a);
  f.held.let_go(a, f.now);  // a number of before lets nothing go
  CHECK(f.held.exchange(a, kLong, f.now) == no(No::Unknown));
  CHECK(f.hidden(r, kShort));
  CHECK_FALSE(f.held.stands(a));
  CHECK_FALSE(f.held.stands(-1));
  f.held.let_go_all(f.now);
  CHECK(f.as_made(r));
  CHECK(f.as_made(q));
  CHECK(f.held.held() == 0);
  CHECK(f.held.count() == 3);
}

TEST_CASE("when the game takes one number of a row back, the whole row goes back") {
  for (std::uint32_t which = 0; which < 4; ++which) {
    CAPTURE(which);
    Fix f;
    const RowPlace r = f.row(1), q = f.row(2);
    const std::array numbers{r.voice, r.text, r.voice_other, r.text_other};
    const std::int32_t a = f.held.hold(r, kLong, f.now), b = f.held.hold(q, kLong, f.now);
    REQUIRE(a >= 0);
    f.g.at[numbers[which].at] = 777;
    f.run(100);
    CHECK_FALSE(f.held.stands(a));
    CHECK(f.g.at[numbers[which].at] == 777);  // the game's own, and left to it
    f.g.at[numbers[which].at] = numbers[which].is;
    CHECK(f.as_made(r));
    CHECK(f.held.stands(b));
    CHECK(f.held.held() == 1);
    CHECK(f.held.places().open_count() == 4);
  }
  Fix f;  // and when the row is another
  const RowPlace r = f.row(1);
  const std::int32_t a = f.held.hold(r, kLong, f.now);
  f.g.at[r.id_at] = 5;
  f.g.wrote.clear();
  f.run(100);
  CHECK_FALSE(f.held.stands(a));
  CHECK(f.g.wrote.empty());
}

TEST_CASE("the other sound goes into both voices, or the row is held as before") {
  Fix f;
  const RowPlace r = f.row(1);
  const std::int32_t a = f.held.hold(r, kLong, f.now);
  REQUIRE(a >= 0);
  f.g.wrote.clear();
  CHECK(f.held.exchange(a, kShort, f.now) == 0);
  CHECK(f.hidden(r, kShort));
  CHECK(f.g.wrote == std::vector<std::uint64_t>{r.voice.at, r.voice_other.at});
  CHECK(f.held.stands(a));
  CHECK(f.held.exchange(a, 123, f.now) == no(No::Unknown));
  CHECK(f.hidden(r, kShort));
  f.g.refuses = r.voice_other.at;  // the second write does not take
  CHECK(f.held.exchange(a, kLong, f.now) == no(No::Failed));
  f.g.refuses = 0;
  CHECK(f.hidden(r, kShort));
  CHECK(f.held.stands(a));
  CHECK(f.held.exchange(a, kLong, f.now) == 0);
  CHECK(f.hidden(r, kLong));
  f.g.at[r.voice_other.at] = 777;  // the game took it: the row is no longer whole
  CHECK(f.held.exchange(a, kShort, f.now) == no(No::NotAtRest));
  CHECK_FALSE(f.held.stands(a));
  CHECK(f.g.at[r.voice_other.at] == 777);
  f.g.at[r.voice_other.at] = r.voice_other.is;
  CHECK(f.as_made(r));
  CHECK(f.held.held() == 0);
}

TEST_CASE("a row with one body's voice alone is held by that one") {
  Fix f;
  RowPlace r = f.row(1);
  f.g.at[r.voice_other.at] = r.voice_other.is = kNoNumber;
  f.g.at[r.text_other.at] = r.text_other.is = kNoNumber;
  const std::int32_t a = f.held.hold(r, kLong, f.now);
  REQUIRE(a >= 0);
  f.run(200);
  CHECK(f.held.stands(a));
  CHECK(f.held.exchange(a, kShort, f.now) == 0);
  CHECK(f.g.at[r.voice.at] == kShort);
  CHECK(f.g.at[r.voice_other.at] == kNoNumber);
  f.held.let_go(a, f.now);
  CHECK(f.as_made(r));
}

TEST_CASE("a second without the caller, or the stop, lets every row go") {
  Fix f;
  const RowPlace r = f.row(1), q = f.row(2);
  const std::int32_t a = f.held.hold(r, kLong, f.now);
  REQUIRE(f.held.hold(q, kShort, f.now) >= 0);
  f.run(1'000, false);
  CHECK(f.held.stands(a));
  f.run(50, false);
  CHECK_FALSE(f.held.stands(a));
  CHECK(f.as_made(r));
  CHECK(f.as_made(q));
  CHECK(f.held.held() == 0);
  const std::int32_t b = f.held.hold(r, kLong, f.now);
  REQUIRE(b >= 0);
  f.held.stop(f.now);
  CHECK(f.held.stopped());
  CHECK_FALSE(f.held.stands(b));
  CHECK(f.as_made(r));
  CHECK(f.held.hold(r, kLong, f.now) == no(No::Stopped));
  CHECK(f.held.exchange(b, kShort, f.now) == no(No::Stopped));
}

TEST_CASE("thirty-two rows stand at one time, over and over") {
  Fix f;
  for (std::uint32_t turn = 0; turn < 40; ++turn) {
    std::vector<std::int32_t> ids;
    for (std::uint32_t n = 0; n < HeldRows::kMost; ++n) {
      ids.push_back(f.held.hold(f.row(n), (n + turn) % 2 == 0 ? kLong : kShort, f.now));
      REQUIRE(ids.back() >= 0);
    }
    f.g.wrote.clear();
    CHECK(f.held.hold(f.row(50), kLong, f.now) == no(No::Full));
    CHECK(f.g.wrote.empty());
    f.run(50);
    for (const std::int32_t id : ids) {
      REQUIRE(f.held.stands(id));
      f.held.let_go(id, f.now);
    }
    REQUIRE(f.held.places().open_count() == 0);
  }
  for (std::uint32_t n = 0; n < HeldRows::kMost; ++n) CHECK(f.as_made(f.row(n)));
  CHECK(f.held.count() == 40 * HeldRows::kMost);
}

}  // namespace
