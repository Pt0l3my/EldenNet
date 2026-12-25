#include <doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <vector>

#include "en/dk/talk.hpp"
#include "en/dk/talk_count.hpp"
#include "invented_talk.hpp"

// Talks made up here, and so are the numbers of what speaks, asks and offers in them.
using namespace en::dk;
using invented::both;
using invented::Bytes;
using invented::came_back;
using invented::either;
using invented::flag;
using invented::handed;
using invented::is;
using invented::no;
using invented::plain;
using invented::still_out;
using invented::TalkBranch;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;
using invented::Words;

namespace {

constexpr std::int32_t kSays = 77, kOffers = 61, kClears = 62, kIf = 5;
constexpr std::int64_t kDead = 201, kFar = 202, kTalkKey = 203, kSpoken = 204, kChosen = 205, kHurt = 206, kHealth = 207;
constexpr std::int64_t kTop = 0x7fff'ffff;
constexpr std::uint32_t kNever = 6000;

TalkCall call(int n, std::vector<Words> numbers = {}) {
  return {6, static_cast<std::int32_t>(kTop - n), std::move(numbers)};
}
TalkCall back(std::int64_t with) { return {7, -1, {plain(with)}}; }
TalkCall says(const Words& line) { return {1, kSays, {line, plain(-1)}}; }
TalkCall says(std::int64_t line) { return says(plain(line)); }
TalkCall offers(std::int64_t answer, std::int64_t text) { return {1, kOffers, {plain(answer), plain(text)}}; }
TalkBranch to(int state, Words words = plain(1)) { return {std::move(words), state}; }
TalkState does(std::vector<TalkCall> calls, std::vector<TalkBranch> branches = {}) {
  return {std::move(branches), std::move(calls)};
}
TalkState waits(std::vector<TalkBranch> branches) { return {std::move(branches)}; }
Words asks(std::int64_t question) { return invented::ask(question); }

// Somebody near who is alive waits for the key, then says `line` by a machine of their own that is handed it, and `more`.
std::vector<TalkMachine> teller(std::int64_t line, std::vector<TalkState> more) {
  std::vector<TalkState> then{does({says(handed(0))}, {to(1, is(asks(kSpoken), 1))})};
  for (TalkState& s : more) then.push_back(std::move(s));
  return {{1,
           {waits({to(4, is(asks(kDead), 1)), to(0, both(flag(kNever), plain(1))),
                   to(3, invented::with(0x94, asks(kFar), plain(12))), to(2, is(asks(kHurt), 1)),
                   to(1, is(asks(kTalkKey), 1))}),
            does({call(0, {plain(line)})}, {to(0, no(still_out()))}), does({says(line + 50)}, {to(0, is(asks(kSpoken), 1))}),
            waits({to(0, invented::with(0x91, asks(kFar), plain(12)))}), waits({})}},
          {kTop, std::move(then)}};
}
// The same, and it ends after the line.
std::vector<TalkMachine> teller(std::int64_t line) { return teller(line, {does({back(0)})}); }

struct Scripts {
  std::deque<Bytes> files;
  std::deque<Talk> talks;
  std::vector<TalkToCount> all;

  void add(std::uint32_t number, const std::vector<TalkMachine>& machines) {
    files.push_back(invented::talk(machines));
    auto t = Talk::open(files.back());
    REQUIRE(t);
    CHECK(t->amiss() == 0);
    talks.push_back(std::move(*t));
    all.push_back({number, &talks.back()});
  }
};

TalkCountAsk ask(const std::vector<std::int32_t>& rows, const std::vector<std::int32_t>& texts = {},
                 const std::vector<PersonsTalk>& people = {}) {
  TalkCountAsk a;
  a.rows = rows, a.texts = texts, a.people = people;
  a.leads.says_bank = 1, a.leads.says_kind = kSays, a.leads.if_bank = kIf;
  a.leads.choices = {{kChosen, 1, kOffers, kClears, {}}};
  a.fixed = {{kNever, false}};
  return a;
}

const TalkCount::Number* number(const TalkCount& c, std::int32_t bank, std::int32_t kind, std::uint32_t place) {
  const auto at = std::find_if(c.numbers.begin(), c.numbers.end(),
                               [&](const auto& n) { return n.bank == bank && n.kind == kind && n.place == place; });
  return at == c.numbers.end() ? nullptr : &*at;
}
const TalkCount::Stir* stir(const TalkCount& c, std::int64_t question, std::int32_t with) {
  const auto at = std::find_if(c.stirs.begin(), c.stirs.end(),
                               [&](const auto& s) { return s.question == question && s.with == with; });
  return at == c.stirs.end() ? nullptr : &*at;
}
std::uint32_t halts(const TalkCount& c, std::uint32_t followed, std::uint32_t flags, TalkHalt why, std::int64_t question) {
  for (const auto& h : c.halts) {
    if (h.stir == followed && h.flags == flags && h.why == why && h.question == question) return h.scripts;
  }
  return 0;
}

}  // namespace

TEST_CASE("the talks' count: the rows that a talk speaks, and whose they are") {
  Scripts s;
  s.add(1001, teller(100));  // speaks 100 and, when hurt, 150
  s.add(1002, teller(200));
  s.add(1003, teller(200));
  s.add(1004, teller(300));
  s.add(1005, {TalkMachine{1, {waits({})}}});
  s.add(1006, {TalkMachine{1, {does({says(invented::elsewise())})}}});
  const std::vector<std::int32_t> rows{100, 101, 102, 150, 200, 201, 250, 300, 301, 302, 303, 350, 351, 400, 500, 501};
  const std::vector<PersonsTalk> people{{1, 1001}, {2, 1002}, {3, 1004}, {4, 1005}, {5, 1007}, {6, 1002}, {6, 1003}};
  const SpokenRows spoken = spoken_rows(s.all, rows, ask(rows).leads);
  CHECK(spoken.of.at(1001) == std::vector<std::int32_t>{100, 101, 102, 150});
  CHECK(spoken.of.at(1002) == std::vector<std::int32_t>{200, 201, 250});
  CHECK(spoken.of.at(1005).empty());
  CHECK(spoken.starts == 6);
  CHECK(spoken.no_row == 0);
  CHECK(spoken.unknown == 1);
  CHECK(spoken.within == 0);
  CHECK(spoken.runs == std::array<std::uint32_t, 11>{2, 2, 1, 1});

  const TalkCount c = count_talks(s.all, ask(rows, {}, people));
  CHECK(c.scripts == 6);
  CHECK(c.rows == 16);
  CHECK(c.silent == 3);
  CHECK(c.shared == 3);  // 200, 201, 250
  using Own = TalkCount::Own;
  // The second and the third talk say the same, so neither is alone: also for the sixth, whose both are.
  CHECK(c.people == std::vector<Own>{Own::Yes, Own::No, Own::Yes, Own::NoRow, Own::NoTalk, Own::Persons, Own::Persons});
  CHECK(c.spoken.of.empty());
}

TEST_CASE("the talks' count: a run ends at the first gap, and a call of a row within it is told") {
  Scripts s;
  s.add(1, {TalkMachine{1, {does({says(10), says(12), says(99)})}}});
  // The call that asks first has its line one number further on.
  s.add(2, {TalkMachine{1, {does({{kIf, kSays, {flag(8), plain(20), plain(-1)}}})}}});
  const std::vector<std::int32_t> rows{10, 11, 12, 13, 20};
  const SpokenRows spoken = spoken_rows(s.all, rows, ask(rows).leads);
  CHECK(spoken.of.at(1) == std::vector<std::int32_t>{10, 11, 12, 13});
  CHECK(spoken.of.at(2) == std::vector<std::int32_t>{20});
  CHECK(spoken.starts == 3);
  CHECK(spoken.no_row == 1);
  CHECK(spoken.within == 1);
  CHECK(spoken.runs == std::array<std::uint32_t, 11>{1, 1, 0, 1});
}

TEST_CASE("the talks' count: which calls and questions there are, and what their numbers are") {
  Scripts s;
  const auto shop = [&](std::int64_t line) {
    return teller(line, {does({{1, kClears}, offers(1, 8001), offers(2, 8002)},
                              {to(2, is(asks(kChosen), 1)), to(3, is(asks(kChosen), 2)), to(3)}),
                         does({says(line + 10)}, {to(3, is(asks(kSpoken), 1))}), does({back(0)})});
  };
  s.add(1, shop(100)), s.add(2, shop(200)), s.add(3, teller(300));
  s.add(4, {TalkMachine{1, {waits({to(0, invented::with(0x93, asks(kHealth), plain(30))),
                                   to(0, invented::with(0x93, asks(kHealth), plain(5000)))})}}});
  const std::vector<std::int32_t> rows{100, 110, 150, 200, 210, 250, 300, 350}, texts{8001, 8002, 8003};
  const TalkCount c = count_talks(s.all, ask(rows, texts));

  const auto* speaks = number(c, 1, kSays, 1);
  REQUIRE(speaks != nullptr);
  CHECK(speaks->known == 8);
  CHECK(speaks->rows == 8);
  CHECK(speaks->texts == 0);
  CHECK(speaks->unknown == 0);  // the machine that speaks is gone through with what it is handed alone
  const auto* its_text = number(c, 1, kOffers, 2);
  REQUIRE(its_text != nullptr);
  CHECK(its_text->known == 4);
  CHECK(its_text->texts == 4);
  CHECK(number(c, 1, kOffers, 1)->small == 4);
  for (const auto& k : c.kinds) {
    CHECK(k.bank != 6);
    if (k.kind == kOffers) {
      CHECK(k.scripts == 2);
      CHECK(k.times == 4);
      CHECK(k.least == 2);
      CHECK(k.most == 2);
    }
  }
  std::vector<std::int64_t> questions;
  for (const auto& q : c.questions) questions.push_back(q.question);
  CHECK(questions == std::vector<std::int64_t>{kDead, kFar, kTalkKey, kSpoken, kChosen, kHurt, kHealth});
  // A number larger than a hundred is told as that, and no more of it.
  std::vector<std::int32_t> health;
  for (const auto& x : c.compared) {
    CHECK(x.with <= 100);
    if (x.question == kHealth) health.push_back(x.with);
  }
  CHECK(health == std::vector<std::int32_t>{TalkCount::kLarger, 30});
  // The question that asks what was chosen is the one that is held against the answers' numbers alone.
  for (const auto& f : c.fits) {
    CHECK(f.scripts == 2);
    if (f.question == kChosen) {
      CHECK(f.compared == 4);
      CHECK(f.offered == 4);
    }
    if (f.question == kFar) CHECK(f.offered == 0);
  }
}

TEST_CASE("the talks' count: finds the answers on the way to a line, and where the run stops then") {
  Scripts s;
  for (std::uint32_t n = 1; n <= 5; ++n) s.add(n, teller(100 * n));
  const TalkCount c = count_talks(s.all, ask({100, 200, 300, 400, 500}));
  CHECK_FALSE(c.cut_short);
  // While idle nobody is dead, far or hurt, and nobody presses the key: no script says anything.
  for (const auto& a : c.answers) {
    if (a.stir == 0 && a.taken) CHECK(a.with == 0);
  }
  for (const auto& x : c.said) {
    if (x.stir == 0) CHECK(x.none == 5);
  }
  REQUIRE(stir(c, kTalkKey, 1) != nullptr);
  CHECK(stir(c, kTalkKey, 1)->scripts == 5);
  CHECK(stir(c, kTalkKey, 1)->lines == 5 * kTalkFlagWays);
  CHECK(stir(c, kTalkKey, 1)->asked == 5);
  CHECK(stir(c, kHurt, 1)->scripts == 5);
  CHECK(stir(c, kDead, 1)->scripts == 0);
  CHECK(stir(c, kDead, 1)->followed == 0);
  for (const auto& q : c.questions) CHECK(q.before == 5);
  const std::uint32_t key = stir(c, kTalkKey, 1)->followed;
  REQUIRE(key != 0);
  // With the key pressed once: the line, its end, and the same question once more.
  for (std::uint32_t way = 0; way < kTalkFlagWays; ++way) CHECK(halts(c, key, way, TalkHalt::Again, kTalkKey) == 5);
  for (const auto& a : c.answers) {
    if (a.stir == key) CHECK(a.question == kSpoken);
  }
}

TEST_CASE("the talks' count: flags that never change stand as they are, but for once") {
  Scripts s;
  constexpr std::uint32_t kAlways = 6001;
  s.add(1, {TalkMachine{1, {waits({to(1, both(flag(kAlways), no(flag(kNever))))}), does({says(100)})}}});
  const std::vector<std::int32_t> rows{100};
  TalkCountAsk a = ask(rows);
  a.fixed.emplace_back(kAlways, true);
  std::vector<std::uint32_t> spoke;
  for (const auto& x : count_talks(s.all, a).said) spoke.push_back(x.one);
  CHECK(spoke == std::vector<std::uint32_t>{1, 1, 1, 1, 1, 1, 0});
}

TEST_CASE("the talks' count: a limit on work ends the search, and says so") {
  Scripts s;
  for (std::uint32_t n = 1; n <= 5; ++n) s.add(n, teller(100 * n));
  const TalkCount c = count_talks(s.all, ask({100, 200, 300, 400, 500}), {.max_work = 3'000});
  CHECK(c.cut_short);
  CHECK(c.work <= 3'000);
  CHECK(c.scripts == 5);
  CHECK(c.spoken.starts == 5);
  const TalkCount none = count_talks({}, ask({}));
  CHECK(none.scripts == 0);
  CHECK_FALSE(none.cut_short);
}

TEST_CASE("the talks' count: every number that it tells of a question's answer is a small one, whatever the scripts") {
  std::mt19937 random(20261225);
  const auto roll = [&](int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); };
  Scripts s;
  for (std::uint32_t n = 1; n <= 60; ++n) {
    std::vector<TalkState> states;
    const int many = 2 + roll(6);
    for (int i = 0; i < many; ++i) {
      TalkState st;
      const int branches = roll(4);
      for (int b = 0; b < branches; ++b) {
        const Words what = is(asks(200 + roll(9)), roll(3) == 0 ? 1000 + roll(9) : roll(4));
        st.branches.push_back(to(roll(many), roll(2) == 0 ? what : both(what, flag(1 + roll(5)))));
      }
      if (roll(2) == 0) st.begins.push_back(says(100 + roll(40)));
      states.push_back(std::move(st));
    }
    s.add(n, {TalkMachine{1, std::move(states)}});
  }
  std::vector<std::int32_t> rows;
  for (std::int32_t r = 100; r < 140; ++r) {
    if (r % 7 != 0) rows.push_back(r);
  }
  const TalkCount c = count_talks(s.all, ask(rows));
  CHECK_FALSE(c.cut_short);
  for (const auto& a : c.answers) CHECK((a.with >= 0 && a.with <= 100));
  for (const auto& a : c.stirs) CHECK((a.with >= 0 && a.with <= 100));
  for (const auto& x : c.compared) CHECK((x.with >= TalkCount::kLarger && x.with <= 100));
  std::uint32_t each = 0;
  for (const auto& h : c.halts) each += h.stir == 0 && h.flags == 0 ? h.scripts : 0;
  CHECK(each == 60);
}
