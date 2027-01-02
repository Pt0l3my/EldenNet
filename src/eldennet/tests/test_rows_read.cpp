// What a person's own list holds now (O285; rows_read.hpp): the questions and the flags between them, a flag that
// changes, what fails or comes late, and another person in between. The reader and the game are stand-ins; every word is
// invented.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "en/shell/rows_read.hpp"

using namespace en;
using namespace en::shell;
using Leads = core::TalkRow::Leads;

namespace {

constexpr TalkWhose kKeeper{11'000'700, 0x0B0A0000, 81100};
constexpr TalkWhose kOther{11'000'800, 0x0B0A0000, 81200};
const proto::ChrHandle kBody{0x500};
const proto::ChrHandle kBody2{0x501};

// A keeper's list: the lamps always, the ford once 7001 stands, and behind that flag the script asks 7002 for the reeds.
struct World {
  RowsReading r;
  std::set<std::uint32_t> set;
  bool reader = true;  // it answers
  bool game = true;    // its flags can be read
  bool buys = false;   // the keeper buys too
  std::uint64_t now = 1000;
  std::uint32_t questions = 0;
  std::uint32_t flags = 0;  // read
  std::optional<core::CoreInput::Rows> got;
  std::vector<TalkList> lists;

  RowsFound answer(const RowsQuestion& q) const {
    const auto flag = [&](std::uint32_t id) -> std::optional<bool> {
      for (const auto& [f, on] : q.flags) {
        if (f == id) return on;
      }
      return std::nullopt;
    };
    RowsFound out;
    out.lists = 2;
    out.all = 4;
    out.asks = {9, 14};
    out.every = lists;
    out.rows.push_back({1, "See the lamps", Leads::Shop});
    out.shops.push_back({1, 100, 120});
    if (buys) out.rows.push_back({4, "Part with something", Leads::Sell});
    if (!flag(7001)) {
      out.needs.push_back(7001);
    } else if (*flag(7001)) {
      out.rows.push_back({2, "Ask after the ford", Leads::Talk});
      if (!flag(7002)) out.needs.push_back(7002);
      else if (*flag(7002)) out.rows.push_back({3, "Ask after the reeds", Leads::Talk});
    }
    return out;
  }
  // The game and the reader answer whatever is asked, for `rounds` steps of 50 ms.
  void run(int rounds = 20) {
    for (int i = 0; i < rounds; ++i) {
      now += 50;
      r.tick(now);
      while (const auto a = r.ask()) {
        if (!game) {
          proto::TalkTold t;
          t.ref = a->ref;
          t.kind = a->kind;
          t.got = proto::TalkTold::Got::Unread;
          r.told(t, now);
          continue;
        }
        proto::TalkTold t;
        t.ref = a->ref;
        t.kind = a->kind;
        t.got = proto::TalkTold::Got::Read;
        for (std::size_t k = 0; k < a->ids.size(); ++k) {
          ++flags;
          if (set.contains(a->ids[k])) t.set |= 1u << k;
        }
        r.told(t, now);
      }
      if (const auto q = r.question()) {
        ++questions;
        CHECK((q->ref & kRowsRefs) != 0);
        r.found(q->ref, reader ? std::optional<RowsFound>(answer(*q)) : std::nullopt, now);
      }
      if (auto rows = r.rows()) got = std::move(rows);
    }
  }
  std::vector<std::string> words() const {
    std::vector<std::string> out;
    if (got) {
      for (const core::TalkRow& row : got->rows.rows) out.push_back(row.words);
    }
    return out;
  }
};

using Words = std::vector<std::string>;

}  // namespace

TEST_CASE("rows: the flags the script asks about are read until none is new, then the entries that hold are told") {
  World w;
  w.run();
  CHECK(w.questions == 0);  // nobody is wanted
  w.set = {7001};
  w.r.want(kBody, kKeeper, w.now);
  w.run();
  CHECK(w.questions == 3);  // none known; 7001 stands; 7002 doesn't
  REQUIRE(w.got);
  CHECK(w.got->rows.body == kBody);
  CHECK(w.words() == Words{"See the lamps", "Ask after the ford"});
  const std::vector<RowsReading::Note> notes = w.r.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == "known");
  CHECK(notes[0].all == 4);
  CHECK(notes[0].held == 2);
  CHECK(notes[0].asks == "9-14");
  CHECK(notes[0].leads == std::array<std::uint32_t, core::TalkRow::kLeads>{0, 1, 1, 0, 0, 0});
  CHECK(notes[0].flags == 2);
  CHECK(notes[0].questions == 3);
  CHECK(notes[0].left == 0);
  CHECK_FALSE(notes[0].changed);
}

TEST_CASE("rows: a list that asks for another flag each time is told after so many questions, with what is left open") {
  RowsReading r;
  r.want(kBody, kKeeper, 1000);
  std::uint32_t questions = 0;
  for (std::uint64_t now = 1000; now < 3000; now += 50) {
    r.tick(now);
    while (const auto a = r.ask()) {
      proto::TalkTold t;
      t.ref = a->ref;
      t.kind = a->kind;
      t.got = proto::TalkTold::Got::Read;
      r.told(t, now);
    }
    if (const auto q = r.question()) {
      RowsFound f;
      f.all = 2;
      f.mute = 1;
      f.needs = {7000 + questions++};
      r.found(q->ref, f, now);
    }
  }
  CHECK(questions == kRowsQuestions);
  const std::vector<RowsReading::Note> notes = r.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].left == 1);
  CHECK(notes[0].mute == 1);
  CHECK(notes[0].held == 0);
}

TEST_CASE("rows: each thing an entry can lead to is counted by itself, the last of them too") {
  RowsReading r;
  r.want(kBody, kKeeper, 1000);
  r.tick(1050);
  while (const auto a = r.ask()) {
    proto::TalkTold t;
    t.ref = a->ref;
    t.kind = a->kind;
    t.got = proto::TalkTold::Got::Read;
    r.told(t, 1050);
  }
  const auto q = r.question();
  REQUIRE(q);
  RowsFound f;
  for (std::size_t i = 0; i < core::TalkRow::kLeads; ++i) {
    for (std::size_t n = 0; n <= i; ++n) f.rows.push_back({1, "See the lamps", static_cast<Leads>(i)});
  }
  f.all = static_cast<std::uint32_t>(f.rows.size());
  r.found(q->ref, f, 1100);
  const std::vector<RowsReading::Note> notes = r.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].leads == std::array<std::uint32_t, core::TalkRow::kLeads>{1, 2, 3, 4, 5, 6});
  CHECK(notes[0].mute == 0);  // what stands behind them is as it was
  CHECK(core::to_string(static_cast<Leads>(core::TalkRow::kLeads - 1)) == "leave");
}

TEST_CASE("rows: the goods behind an entry are known as long as the entries that were told") {
  World w;
  w.buys = true;
  w.r.want(kBody, kKeeper, w.now);
  CHECK_FALSE(w.r.shop_of());
  CHECK_FALSE(w.r.sells());
  w.run();
  CHECK(w.r.sells());
  CHECK(w.r.sells(4));
  CHECK_FALSE(w.r.sells(1));
  CHECK(w.r.shop_of(1) == ShopRows{1, 100, 120});
  CHECK(w.r.shop_of() == ShopRows{1, 100, 120});
  CHECK_FALSE(w.r.shop_of(2));
  w.reader = false;
  w.set = {7001};  // asked anew, and no answer
  w.run(80);
  CHECK_FALSE(w.r.shop_of());
  CHECK_FALSE(w.r.sells());
  w.reader = true;
  w.run(400);
  CHECK(w.r.shop_of(1));
  w.r.want(kBody2, kOther, w.now);
  CHECK_FALSE(w.r.shop_of());
  CHECK_FALSE(w.r.sells(4));
  w.run();
  CHECK(w.r.shop_of(1));
  w.r.want(std::nullopt, {}, w.now);
  CHECK_FALSE(w.r.shop_of());
}

namespace {

TalkList one_list(Leads leads) {
  TalkList l;
  l.first = true;
  l.rows = {{1, "See the lamps", true, leads}};
  return l;
}

}  // namespace

TEST_CASE("rows: all the talk's lists are known as long, and since when no flag has changed them, by a look made at once") {
  World w;
  w.lists = {one_list(Leads::Shop)};
  w.r.want(kBody, kKeeper, w.now);
  CHECK_FALSE(w.r.lists(w.now));
  w.run();
  const auto known = w.r.lists(w.now);
  REQUIRE(known);
  CHECK(known->all == w.lists);
  CHECK(known->whole);
  CHECK(known->as_of_ms <= 1050);  // when its flags were first read
  const std::uint64_t asked = w.now;
  w.r.look_now();
  w.run(2);
  CHECK(w.r.lists(w.now)->as_of_ms == asked + 50);
  w.run(10);
  CHECK(w.r.lists(w.now)->as_of_ms == asked + 50);  // one look, and then as before
  // A flag that has changed: as of the look that saw it, once the answer is there.
  w.set = {7001};
  w.reader = false;
  const std::uint64_t changed = w.now;
  w.r.look_now();
  w.run(1);
  CHECK_FALSE(w.r.lists(w.now));  // no answer came
  w.reader = true;
  w.run(400);
  REQUIRE(w.r.lists(w.now));
  CHECK(w.r.lists(w.now)->as_of_ms > changed);
  w.r.want(kBody2, kOther, w.now);
  CHECK_FALSE(w.r.lists(w.now));
}

TEST_CASE("rows: lists that hang on no flag hold up to now, and those that lack something aren't whole") {
  RowsReading r;
  r.want(kBody, kKeeper, 1000);
  r.tick(1000);
  const auto q = r.question();
  REQUIRE(q);
  RowsFound f;
  f.every = {one_list(Leads::Talk)};
  SUBCASE("nothing left out") {}
  SUBCASE("something is") { f.more = true; }
  r.found(q->ref, f, 1100);
  REQUIRE(r.lists(5000));
  CHECK(r.lists(5000)->as_of_ms == 5000);
  CHECK(r.lists(5000)->whole == !f.more);
}

TEST_CASE("rows: while they are wanted a flag that changes asks for them anew, and nothing else does") {
  World w;
  w.set = {7001};
  w.r.want(kBody, kKeeper, w.now);
  w.run();
  w.got.reset();
  w.questions = 0;
  w.run(200);  // ten seconds: looked at, and the same
  CHECK(w.questions == 0);
  CHECK(w.flags > 2);
  CHECK_FALSE(w.got);
  w.set.insert(7002);
  w.run(80);
  CHECK(w.questions == 1);
  CHECK(w.words() == Words{"See the lamps", "Ask after the ford", "Ask after the reeds"});
  CHECK(w.r.notes().back().changed);
  w.set.clear();
  w.run(80);
  CHECK(w.words() == Words{"See the lamps"});
}

TEST_CASE("rows: somebody else between: nothing of the first is told for them, and the second time one question does") {
  World w;
  w.set = {7001};
  w.r.want(kBody, kKeeper, w.now);
  w.run();
  w.got.reset();
  w.r.want(kBody2, kOther, w.now);
  const auto q = w.r.question();  // the reader has it, and is slow
  REQUIRE(q);
  w.r.want(kBody, kKeeper, w.now);
  w.r.found(q->ref, w.answer(*q), w.now);
  CHECK_FALSE(w.r.rows());
  w.questions = 0;
  w.run();
  CHECK(w.questions == 1);  // which flags count is known
  CHECK(w.words() == Words{"See the lamps", "Ask after the ford"});
  // Nobody at all: nothing more is asked.
  w.r.want(std::nullopt, {}, w.now);
  w.questions = 0;
  w.flags = 0;
  w.run(200);
  CHECK(w.questions == 0);
  CHECK(w.flags == 0);
}

TEST_CASE("rows: a reader that fails, or says nothing, is asked again a few times; what was told goes") {
  World w;
  w.reader = false;
  w.r.want(kBody, kKeeper, w.now);
  w.run(100);
  CHECK(w.questions == 1);
  CHECK_FALSE(w.got);  // nothing was told, so nothing is taken back
  w.run(1000);
  CHECK(w.questions == kRowsTries);
  std::vector<RowsReading::Note> notes = w.r.notes();
  REQUIRE(notes.size() == kRowsTries);
  CHECK(notes[0].what == "failed");
  // One that was well, and then is not.
  World v;
  v.set = {7001};
  v.r.want(kBody, kKeeper, v.now);
  v.run();
  CHECK(v.words().size() == 2);
  v.reader = false;
  v.set.insert(7002);
  v.run(80);
  REQUIRE(v.got);
  CHECK(v.words().empty());
  v.reader = true;
  v.run(300);
  CHECK(v.words().size() == 3);
  // The game's flags can't be read.
  World f;
  f.game = false;
  f.r.want(kBody, kKeeper, f.now);
  f.run();
  CHECK_FALSE(f.got);
  notes = f.r.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == "flags");
  // An answer that never comes.
  World n;
  n.r.want(kBody, kKeeper, n.now);
  REQUIRE(n.r.question());
  n.r.tick(n.now + kTalkReadMs);
  CHECK(n.r.notes().empty());
  n.r.tick(n.now + kTalkReadMs + 1);
  notes = n.r.notes();
  REQUIRE(notes.size() == 1);
  CHECK(notes[0].what == "late");
}
