// The ledger under the rules of a talk taken over (O267), over a small memory of the test's own. Under the trials'
// rules it is tested in src/en-trial/tests/test_ledger.cpp.
#include <doctest.h>

#include <array>
#include <map>
#include <vector>

#include "en/ledger/ledger.hpp"

namespace {

using namespace en::ledger;

constexpr std::uint64_t kSec = 1'000'000, kMs = 1'000, kTable = 0x10000, kData = 0x80000;
constexpr std::uint32_t kLong = 700005000, kShort = 700001000;
constexpr auto no(No why) { return static_cast<std::int32_t>(why); }

struct Game final : Memory {
  std::map<std::uint64_t, std::uint64_t> at;
  std::vector<std::uint64_t> wrote;     // the addresses, in the order of the writes
  std::uint64_t refuses = 0, not_plain = 0;  // a place that takes no write, and one that is none of the game's data
  bool plain(std::uint64_t address, std::uint32_t) noexcept override {
    return address != not_plain && at.contains(address);
  }
  bool read(std::uint64_t address, std::uint32_t size, std::uint64_t& value) noexcept override {
    if (!at.contains(address)) return false;
    value = size == 4 ? at[address] & 0xFFFFFFFFu : at[address];
    return true;
  }
  bool write(std::uint64_t address, std::uint32_t, std::uint64_t value) noexcept override {
    if (address == refuses) return false;
    wrote.push_back(address);
    at[address] = value;
    return true;
  }
};

// Row `n` of a made-up list, with both bodies' numbers.
struct Fix {
  Game g;
  Ledger l{g, kTalkRules};
  std::uint64_t now = 5 * kSec;
  std::array<std::int32_t, 4> ids{};

  Fix() { REQUIRE(l.give({kLong, kShort})); }
  RowPlace row(std::uint32_t n) {
    RowPlace r;
    r.id = 1000 + n;
    r.id_at = kTable + n * 24;
    r.offset_at = r.id_at + 8;
    r.offset = 0x500 + n * 96;
    const std::uint64_t data = kData + n * 96;
    r.text = {data + 0x4, 40000 + n};
    r.voice = {data + 0x8, 400000 + n * 10};
    r.text_other = {data + 0x28, 40000 + n};
    r.voice_other = {data + 0x2C, 400001 + n * 10};
    if (!g.at.contains(r.id_at)) {
      g.at[r.id_at] = r.id;
      g.at[r.offset_at] = r.offset;
      for (const auto& f : {r.text, r.voice, r.text_other, r.voice_other}) g.at[f.at] = f.is;
    }
    return r;
  }
  bool as_made(const RowPlace& r) {
    return g.at[r.text.at] == r.text.is && g.at[r.voice.at] == r.voice.is && g.at[r.text_other.at] == r.text_other.is &&
           g.at[r.voice_other.at] == r.voice_other.is;
  }
  bool hidden(const RowPlace& r, std::uint32_t mute) {
    return g.at[r.text.at] == kNoNumber && g.at[r.voice.at] == mute && g.at[r.text_other.at] == kNoNumber &&
           g.at[r.voice_other.at] == mute;
  }
  void run(std::uint64_t ms, bool heard = true) {
    for (std::uint64_t i = 0; i < ms; i += 25) {
      now += 25 * kMs;
      if (heard) l.heard(now);
      l.tick(now);
    }
  }
};

TEST_CASE("a row is hidden whole, for both bodies, and goes back whole") {
  Fix f;
  const RowPlace r = f.row(1), other = f.row(2);
  CHECK(f.l.open_row(r, kLong, f.ids, f.now) == 0);
  CHECK(f.hidden(r, kLong));
  CHECK(f.as_made(other));
  CHECK(f.g.wrote.size() == 4);
  CHECK(f.l.open_count() == 4);
  f.run(5'000);
  CHECK(f.g.wrote.size() == 4);  // written once, and left alone while it stands
  for (const std::int32_t id : f.ids) f.l.close(id, f.now);
  CHECK(f.as_made(r));
  CHECK(f.l.open_count() == 0);
  CHECK(f.l.ended()[static_cast<std::size_t>(End::Back)] == 4);
}

TEST_CASE("a row of which one place is refused stays as the game made it") {
  Fix f;
  const RowPlace r = f.row(1);
  for (const std::uint64_t at : {r.voice.at, r.voice_other.at, r.text.at, r.text_other.at}) {
    for (const No why : {No::Failed, No::NotAtRest, No::NotPlain}) {
      CAPTURE(at - kData);
      CAPTURE(no(why));
      const std::uint64_t is = f.g.at[at];
      if (why == No::Failed) f.g.refuses = at;
      if (why == No::NotAtRest) f.g.at[at] = 12345;
      if (why == No::NotPlain) f.g.not_plain = at;
      CHECK(f.l.open_row(r, kLong, f.ids, f.now) == no(why));
      if (why == No::NotAtRest) CHECK(f.g.at[at] == 12345);
      f.g.at[at] = is;
      f.g.refuses = f.g.not_plain = 0;
      CHECK(f.as_made(r));
      CHECK(f.ids == std::array<std::int32_t, 4>{-1, -1, -1, -1});
      CHECK(f.l.open_count() == 0);
    }
  }
  f.g.at[r.offset_at] += 96;  // the row lies elsewhere now
  CHECK(f.l.open_row(r, kLong, f.ids, f.now) == no(No::Unguarded));
  CHECK(f.as_made(r));
}

TEST_CASE("a number that is none is left alone, and a row without a voice is refused") {
  Fix f;
  RowPlace r = f.row(1);
  f.g.at[r.text_other.at] = r.text_other.is = kNoNumber;
  f.g.at[r.voice_other.at] = r.voice_other.is = 0;
  CHECK(f.l.open_row(r, kShort, f.ids, f.now) == 0);
  CHECK(f.g.at[r.voice.at] == kShort);
  CHECK(f.g.at[r.text.at] == kNoNumber);
  CHECK(f.g.at[r.voice_other.at] == 0);
  CHECK(f.l.open_count() == 2);
  CHECK(f.ids[1] == -1);
  CHECK(f.ids[3] == -1);
  f.l.close_all(f.now);
  CHECK(f.as_made(r));
  RowPlace dumb = f.row(2);
  f.g.at[dumb.voice.at] = dumb.voice.is = kNoNumber;
  CHECK(f.l.open_row(dumb, kShort, f.ids, f.now) == no(No::Unknown));
  CHECK(f.as_made(dumb));
}

TEST_CASE("under a talk's rules a voice goes to a silent sound that was given and to nothing else") {
  Fix f;
  const RowPlace r = f.row(1);
  for (const std::uint32_t ours : {kNoNumber, 400999u, 0u, 400020u}) {  // none, soundless, 0, another line's
    CAPTURE(ours);
    CHECK(f.l.open(ask_of(r, Place::LineVoice, ours), f.now) == no(No::Unknown));
  }
  CHECK(f.l.open(ask_of(r, Place::LineText, 40002), f.now) == no(No::Unknown));  // never another text
  CHECK(f.l.open(ask_of(r, Place::LineText, kLong), f.now) == no(No::Unknown));
  Ask look{Place::Look, 1, kTable, f.g.at[kTable], 7, {}};
  look.guard[0] = {r.id_at, r.id, 4, 0};
  f.g.at[kTable] = 0;
  look.rest = 0;
  CHECK(f.l.open(look, f.now) == no(No::Unknown));  // and nobody's look
  CHECK(f.l.open_row(r, 0, f.ids, f.now) == no(No::Unknown));
  CHECK(f.l.open_row(r, kLong + 1, f.ids, f.now) == no(No::Unknown));
  RowPlace same = f.row(3);  // a sound that was not given is refused, even where a row's voices are that very one
  f.g.at[same.voice.at] = f.g.at[same.voice_other.at] = same.voice.is = same.voice_other.is = 555000;
  CHECK(f.l.open_row(same, 555000, f.ids, f.now) == no(No::Unknown));
  CHECK(f.g.wrote.empty());
  Ledger none(f.g, kTalkRules);  // no silent sound was found: nothing is hidden at all
  CHECK(none.open_row(r, kLong, f.ids, f.now) == no(No::Unknown));
  CHECK(none.open_row(r, 0, f.ids, f.now) == no(No::Unknown));
  CHECK(f.g.wrote.empty());
}

TEST_CASE("one silent sound goes for the other in one write") {
  Fix f;
  const RowPlace r = f.row(1);
  REQUIRE(f.l.open_row(r, kLong, f.ids, f.now) == 0);
  f.run(1'000);
  f.g.wrote.clear();
  CHECK(f.l.exchange(f.ids[0], kShort, f.now) == 0);
  CHECK(f.g.wrote == std::vector<std::uint64_t>{r.voice.at});
  CHECK(f.g.at[r.voice.at] == kShort);
  CHECK(f.l.exchange(f.ids[0], kShort, f.now) == 0);  // it stands there already
  CHECK(f.g.wrote.size() == 1);
  CHECK(f.l.exchange(f.ids[0], kNoNumber, f.now) == no(No::Unknown));
  CHECK(f.l.exchange(f.ids[0], r.voice.is, f.now) == no(No::Unknown));  // back is `close`'s
  CHECK(f.l.exchange(f.ids[2], kShort, f.now) == no(No::Unknown));      // a text has but none
  CHECK(f.l.exchange(99, kShort, f.now) == no(No::Unknown));
  f.run(1'000);
  CHECK(f.g.at[r.voice.at] == kShort);  // it stays what stands there, and is not taken for the game's
  f.l.close(f.ids[0], f.now);
  CHECK(f.g.at[r.voice.at] == r.voice.is);
  CHECK(f.l.exchange(f.ids[0], kLong, f.now) == no(No::Unknown));  // it has ended
  // Where the game has put something else, or the row is another, we let go and write nothing.
  f.g.wrote.clear();
  f.g.at[r.voice_other.at] = 555;
  CHECK(f.l.exchange(f.ids[1], kShort, f.now) == no(No::NotAtRest));
  CHECK(f.g.at[r.voice_other.at] == 555);
  CHECK(f.l.told(f.ids[1]).end == End::Taken);
  const RowPlace q = f.row(2);
  REQUIRE(f.l.open_row(q, kLong, f.ids, f.now) == 0);
  f.g.wrote.clear();
  f.g.at[q.id_at] = 4;
  CHECK(f.l.exchange(f.ids[0], kShort, f.now) == no(No::Unguarded));
  CHECK(f.l.told(f.ids[0]).end == End::Gone);
  CHECK(f.g.wrote.empty());
}

TEST_CASE("ended places are free again, for as many talks as a session has") {
  Fix f;
  std::array<std::int32_t, 4> first{};
  for (std::uint32_t n = 0; n < 500; ++n) {
    const RowPlace r = f.row(n % 7);
    REQUIRE(f.l.open_row(r, kLong, f.ids, f.now) == 0);
    if (n == 0) first = f.ids;
    REQUIRE(f.hidden(r, kLong));
    f.run(50);
    for (const std::int32_t id : f.ids) f.l.close(id, f.now);
    REQUIRE(f.as_made(r));
  }
  CHECK(f.l.count() == 2'000);
  CHECK(f.l.ended()[static_cast<std::size_t>(End::Back)] == 2'000);
  // The number of a place long ended says nothing of whoever has its slot now, and closes nothing of theirs.
  const RowPlace r = f.row(3);
  REQUIRE(f.l.open_row(r, kLong, f.ids, f.now) == 0);
  CHECK(f.l.told(first[0]).writes == 0);
  for (const std::int32_t id : first) f.l.close(id, f.now);
  for (std::int32_t id = 0; id < 128; ++id) f.l.close(id, f.now);
  CHECK(f.hidden(r, kLong));
}

TEST_CASE("without room for a whole row nothing of it is written") {
  Fix f;
  std::vector<RowPlace> rows;
  for (std::uint32_t n = 0; n < 32; ++n) {
    rows.push_back(f.row(n));
    REQUIRE(f.l.open_row(rows.back(), n % 2 == 0 ? kLong : kShort, f.ids, f.now) == 0);
  }
  CHECK(f.l.open_count() == 128);
  f.l.close(f.ids[0], f.now);
  f.g.wrote.clear();
  const RowPlace more = f.row(40);
  CHECK(f.l.open_row(more, kLong, f.ids, f.now) == no(No::Full));
  CHECK(f.g.wrote.empty());
  CHECK(f.l.open_row(rows[0], kLong, f.ids, f.now) == no(No::Full));
  f.l.close_all(f.now);
  for (const RowPlace& r : rows) CHECK(f.as_made(r));
  CHECK(f.l.open_row(more, kLong, f.ids, f.now) == 0);
}

TEST_CASE("everything goes back a second after the caller was last heard, and it may begin anew") {
  Fix f;
  const RowPlace r = f.row(1), q = f.row(2);
  REQUIRE(f.l.open_row(r, kLong, f.ids, f.now) == 0);
  REQUIRE(f.l.open_row(q, kShort, f.ids, f.now) == 0);
  f.run(600'000);  // ten minutes over a list of wares, the caller heard all along
  CHECK(f.hidden(r, kLong));
  CHECK(f.hidden(q, kShort));
  f.run(1'000, false);
  CHECK(f.hidden(r, kLong));
  f.run(50, false);
  CHECK(f.as_made(r));
  CHECK(f.as_made(q));
  CHECK_FALSE(f.l.stopped());
  CHECK(f.l.open_row(r, kLong, f.ids, f.now) == 0);
  f.l.stop(f.now);
  CHECK(f.as_made(r));
  CHECK(f.l.open_row(r, kLong, f.ids, f.now) == no(No::Stopped));
  CHECK(f.l.exchange(f.ids[0], kShort, f.now) == no(No::Stopped));
}

TEST_CASE("half an hour is the most that a row stays hidden, whatever the caller says") {
  Fix f;
  const RowPlace r = f.row(1);
  REQUIRE(f.l.open_row(r, kLong, f.ids, f.now) == 0);
  f.run(1'800'000);
  CHECK(f.hidden(r, kLong));
  f.run(100);
  CHECK(f.as_made(r));
}

}  // namespace
