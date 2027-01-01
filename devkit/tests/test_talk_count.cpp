#include <doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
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

namespace {

// Somebody made of small machines, as the game's own scripts are LIKELY made: one that waits a moment, one that looks
// after another player's world, one that looks after death, one that waits for the key where nothing is in the way, one
// that ends what is open, one that says a line and hears it out, and the talk itself.
constexpr std::int64_t kLastsFor = 103, kLastsSteps = 102, kGuest = 214, kInTheWay = 219, kStruck = 209, kEnded = 257,
                       kBoxUp = 258, kListUp = 259, kArea = 256, kChose = 223;
enum : int { kMain, kGuests, kAlive, kDying, kWaits, kEnds, kLine, kTalks };
Words above(const Words& a, const Words& b) { return invented::with(0x94, a, b); }
Words is_so(std::int64_t question) { return is(asks(question), 1); }
Words not_so(std::int64_t question) { return is(asks(question), 0); }
Words done() { return no(still_out()); }
TalkCall sets(const Words& which, std::int64_t on) { return {1, 11, {which, plain(on)}}; }

std::vector<TalkMachine> person(std::int64_t line) {
  const Words free = both(both(not_so(kInTheWay), not_so(kGuest)), not_so(kDead));
  TalkState talking = does({call(kTalks, {plain(line)})},
                           {to(0, done()), to(2, either(above(asks(kFar), handed(1)), is_so(kStruck)))});
  talking.lasts = {{kIf, 139, {is_so(kEnded), plain(-1), plain(0)}}, {kIf, 5, {not_so(kBoxUp)}}};
  std::vector<TalkMachine> all{
      {1, {does({call(kMain, {invented::part(1.5f), plain(12), plain(line)})}, {to(1, done())}), does({})}},
      {kTop - kMain,
       {waits({to(1, above(asks(kLastsFor), handed(0)))}), does({call(kAlive, {handed(1), handed(2)})}, {to(2, is_so(kGuest))}),
        does({call(kGuests)}, {to(1, not_so(kGuest))})}},
      {kTop - kGuests, {waits({})}},
      {kTop - kAlive,
       {does({call(kWaits, {plain(6000), plain(6001)})}, {to(1, done()), to(3, either(is_so(kDead), flag(4000)))}), talking,
        does({call(kEnds)}, {to(0, done())}), does({call(kDying)}, {to(0, done())})}},
      {kTop - kDying, {does({says(line + 90)}, {to(1, is(asks(kEnded), 1))}), does({back(0)})}},
      {kTop - kWaits,
       {waits({to(1, free)}), waits({to(2, flag(handed(1)))}), waits({to(3, no(flag(handed(0))))}),
        waits({to(0, no(free)), to(0, no(flag(handed(1)))), to(0, flag(handed(0))), to(4, asks(kArea))}), does({back(0)})}},
      {kTop - kEnds,
       {waits({{no(is_so(kEnded)), 1, {}, {}}, to(2)}), does({{1, 9}}, {to(2)}),
        waits({to(3, is_so(kBoxUp)), to(4)}), does({{1, 22}}, {to(4)}), waits({to(5, both(is_so(kListUp), no(is_so(kBoxUp)))), to(6)}),
        does({{1, 12}}, {to(6)}), does({back(0)})}},
      {kTop - kLine,
       {does({call(kEnds)}, {to(1, both(done(), is_so(kEnded)))}),
        does({sets(handed(1), 1), says(handed(0))}, {to(2, both(is_so(kEnded), above(asks(kLastsSteps), plain(1))))}),
        does({sets(handed(1), 0), back(0)})}},
      {kTop - kTalks,
       {waits({to(1, no(flag(4001))), to(3)}), does({call(kLine, {handed(0), plain(4002)})}, {to(2, is(came_back(), 0))}),
        does({sets(plain(4001), 1)}, {to(3)}),
        does({call(kEnds)}, {to(4, done())}),
        does({{1, kClears}, offers(1, 900), offers(9, 901), {1, 10, {plain(1)}}}, {to(5, no(both(is_so(kListUp), not_so(kBoxUp))))}),
        waits({to(6, is(asks(kChose), 1)), to(7, is(asks(kChose), 9))}),
        does({call(kLine, {invented::with(0x8c, handed(0), plain(10)), plain(4002)})}, {to(3, is(came_back(), 0))}),
        does({call(kLine, {invented::with(0x8c, handed(0), plain(20)), plain(4002)})}, {to(8, is(came_back(), 0))}), does({back(0)})}}};
  return all;
}

}  // namespace

TEST_CASE("the talks' count: people made of machines, as the game's are, are heard once the key is pressed") {
  Scripts s;
  std::vector<std::int32_t> rows;
  for (std::uint32_t n = 1; n <= 4; ++n) {
    s.add(n, person(1000 * n));
    for (const int r : {0, 10, 20, 90}) rows.push_back(static_cast<std::int32_t>(1000 * n) + r);
  }
  TalkCountAsk a = ask(rows);
  a.leads.clocks = talk_leads().clocks;
  a.leads.choices = {{kChose, 1, kOffers, kClears, {}}};
  a.leads.answers = {{kArea, 0}, {kEnded, 1}, {kBoxUp, 0}, {kListUp, 0}};
  a.fixed = {{6000, false}, {6001, true}};
  const TalkCount c = count_talks(s.all, a);
  CHECK_FALSE(c.cut_short);
  // Nobody there: with no flag set they wait, and say nothing.
  CHECK(halts(c, 0, 0, TalkHalt::Waits, 0) == 4);
  REQUIRE(stir(c, kArea, 1) != nullptr);
  CHECK(stir(c, kArea, 1)->on == 4);  // nothing is said yet: they ask on, and that is followed
  const std::uint32_t key = stir(c, kArea, 1)->followed;
  REQUIRE(key != 0);
  // The key: the first line, and then the list.
  CHECK(halts(c, key, 0, TalkHalt::Choice, kChose) == 4);
  // Behind each of its two answers a line: after the first the list once more, after the second the talk is over.
  CHECK(halts(c, TalkCount::kBehind, 0, TalkHalt::Choice, kChose) == 4);
  CHECK(halts(c, TalkCount::kBehind, 0, TalkHalt::Again, kArea) == 4);
  const auto after = std::find_if(c.said.begin(), c.said.end(),
                                  [](const auto& x) { return x.stir == TalkCount::kBehind && x.flags == 0; });
  REQUIRE(after != c.said.end());
  CHECK(after->one == 8);
  for (const auto& x : c.halts) {
    CAPTURE(x.stir);
    CAPTURE(x.flags);
    CAPTURE(x.question);
    CHECK(x.why != TalkHalt::Unclear);
    CHECK(x.why != TalkHalt::Odd);
  }
}

TEST_CASE("the talks' count: talks in the frame that the game's own have come to the key by the leads alone, and to their lines") {
  Scripts s;
  for (std::uint32_t n = 1; n <= 4; ++n) s.add(n, invented::framed(kSays));
  const std::vector<std::int32_t> rows{100, 110, 200, 210, 700};
  TalkCountAsk a = ask(rows);
  a.leads = talk_leads(), a.leads.says_kind = kSays;
  a.fixed = {{kFlagAlwaysOff, false}, {kFlagAlwaysOn, true}};
  const TalkCount c = count_talks(s.all, a);
  CHECK_FALSE(c.cut_short);
  for (std::uint32_t way = 0; way < kTalkFlagWays; ++way) {
    CAPTURE(way);
    CHECK(halts(c, 0, way, TalkHalt::Waits, 0) == 4);
  }
  // What they talk of is a part that no call leads to: the frame begins it by its number, and it says so when it is over.
  for (const std::int32_t kind : {119, 120}) {
    const TalkCount::Number* n = number(c, 1, kind, 1);
    REQUIRE(n != nullptr);
    CHECK(n->known == 4);
    CHECK(n->unknown == 0);
    CHECK(n->parts == 4);
  }
  CHECK(number(c, 1, kSays, 1)->parts == 0);
  const TalkCount::Stir* key = stir(c, kTalkKeyAsked, 1);
  REQUIRE(key != nullptr);
  CHECK(key->asked == 4);
  CHECK(key->scripts == 4);
  REQUIRE(key->followed != 0);
  CHECK(halts(c, key->followed, 0, TalkHalt::Again, kTalkKeyAsked) == 4);
  // With all flags off, those that never change too, nothing lets them talk.
  CHECK(halts(c, key->followed, kTalkFlagWays - 1, TalkHalt::Waits, 0) == 4);
  for (const auto& x : c.halts) {
    CAPTURE(x.question);
    CHECK((x.why == TalkHalt::Waits || x.why == TalkHalt::Again));
  }
}

namespace {

using What = TalkCount::Sought::What;
std::array<std::uint32_t, 4> sought(const TalkCount& c, What what, std::int64_t of = 0, std::int64_t with = 0) {
  for (const auto& x : c.sought) {
    if (x.what == what && x.of == of && x.with == with) return x.n;
  }
  return {};
}
// The frame that the game's own talks have, with this as what is talked of once the key is pressed.
std::vector<TalkMachine> framed_with(std::vector<TalkState> what, std::int64_t part = 1000) {
  std::vector<TalkMachine> all = invented::framed(kSays, part);
  constexpr std::size_t kTalkedOf = 5;
  REQUIRE(all.size() > kTalkedOf);
  REQUIRE(all[kTalkedOf].number == kTop - 4);
  all[kTalkedOf].states = std::move(what);
  return all;
}
TalkState tells(std::int64_t line, std::int64_t mark) {
  return does({call(5, {plain(line), plain(mark)})}, {to(4, no(still_out()))});
}
TalkCount counted_in_the_frame(const Scripts& s, const TalkCountLimits& limits = {}) {
  const std::vector<std::int32_t> rows{100, 110, 200, 210, 700};
  TalkCountAsk a = ask(rows);
  a.leads = talk_leads(), a.leads.says_kind = kSays;
  a.fixed = {{kFlagAlwaysOff, false}, {kFlagAlwaysOn, true}};
  return count_talks(s.all, a, limits);
}

}  // namespace

TEST_CASE("the talks' count: where the key brings no line, the flags with which it does are found") {
  Scripts s;
  const Words one = both(flag(501), no(flag(502))), other = both(both(flag(503), flag(504)), no(flag(505)));
  // Either of two lines, each with flags of its own; else nothing.
  s.add(1, framed_with({waits({to(1, one), to(2, other), to(4)}), tells(100, 10), tells(200, 11), waits({}), does({back(0)})}));
  // One flag to come to another state, and one there: neither alone brings a line.
  s.add(2, framed_with({waits({to(3, flag(511)), to(4)}), tells(100, 10), tells(200, 11),
                        waits({to(1, both(flag(512), flag(513))), to(4)}), does({back(0)})}));
  // It speaks only where two that are off are on together, and the one before it holds else.
  s.add(3, framed_with({waits({to(4, no(both(flag(521), flag(522)))), to(1)}), tells(100, 10), tells(200, 11), waits({}),
                        does({back(0)})}));
  const TalkCount c = counted_in_the_frame(s);
  CHECK_FALSE(c.cut_short);
  const auto silent = sought(c, What::Silent);
  CHECK(silent[0] == 3);
  CHECK(silent[1] > 3);
  CHECK(silent[2] == 0);
  CHECK(sought(c, What::Answers, 0) == std::array<std::uint32_t, 4>{3, 0, 3, 0});  // by flags alone, and two lines
  CHECK(sought(c, What::Flags, 1)[0] == 1);
  CHECK(sought(c, What::Flags, 2)[0] == 1);
  CHECK(sought(c, What::Flags, 3)[0] == 1);
  CHECK(sought(c, What::Then, static_cast<std::int64_t>(TalkHalt::Again), kTalkKeyAsked)[0] == 3);
  CHECK(sought(c, What::Variant, 1)[0] == 0);
  CHECK(sought(c, What::Variant, 2)[0] == 0);
  for (const auto& x : c.sought) CHECK(x.what != What::Answer);
}

TEST_CASE("the talks' count: an answer that keeps a script silent behind the key is told, and what never speaks as well") {
  Scripts s;
  // 228 has 0 by the leads: here it would have to be 1, and a flag set besides.
  s.add(1, framed_with({waits({to(1, both(is(asks(228), 1), flag(501))), to(4)}), tells(100, 10), tells(200, 11), waits({}),
                        does({back(0)})}));
  s.add(2, framed_with({waits({to(4)}), waits({}), waits({}), waits({}), does({back(0)})}));  // nothing to say
  const TalkCount c = counted_in_the_frame(s);
  CHECK_FALSE(c.cut_short);
  CHECK(sought(c, What::Silent)[0] == 2);
  CHECK(sought(c, What::Answers, 0)[0] == 0);
  CHECK(sought(c, What::Answers, 1) == std::array<std::uint32_t, 4>{1, 0, 1, 0});
  // The other one only cries out when it is struck: that is told apart.
  CHECK(sought(c, What::Answers, 4) == std::array<std::uint32_t, 4>{1, 1, 0, 0});
  CHECK(sought(c, What::Answer, 5, 1) == std::array<std::uint32_t, 4>{1, 1, 0, 0});
  CHECK(sought(c, What::Answer, 228, 1) == std::array<std::uint32_t, 4>{1, 1, 0, 0});
  CHECK(sought(c, What::Flags, 1)[0] == 1);
  // What is asked on the way round, and what is done there.
  const auto since = [&](std::int64_t question, std::int32_t with) {
    for (const auto& x : c.stays) {
      if (x.calling == TalkCount::kSince && x.question == question && x.with == with) return x.scripts;
    }
    return std::array<std::uint32_t, 5>{};
  };
  CHECK(since(228, 1) == std::array<std::uint32_t, 5>{1, 0, 0, 0, 0});
  CHECK(since(kTalkKeyAsked, 1)[0] == 2);  // where it comes back to
  const auto done = [&](std::int32_t bank, std::int32_t kind) {
    for (const auto& x : c.done) {
      if (x.bank == bank && x.kind == kind) return x.scripts;
    }
    return 0u;
  };
  CHECK(done(6, 0) == 2);
  CHECK(done(7, -1) == 2);
  CHECK(done(1, kSays) == 0);
}

namespace {

// Talks of a few states in a row, each with branches that ask two flags; most of them end the talk, and only the last state
// speaks. This goes every way through them, with the flags that it has settled so far: whether any brings a line.
struct Guarded {
  struct Branch {
    std::uint32_t one = 0, other = 0;
    bool other_set = false;
    std::size_t to = 0;
  };
  static constexpr std::uint32_t kLast = 700;
  std::vector<std::vector<Branch>> states;
  std::map<std::uint32_t, bool> set;

  bool with(std::uint32_t f, bool on, const std::function<bool()>& next) {
    if (const auto at = set.find(f); at != set.end()) return at->second == on && next();
    set[f] = on;
    const bool ok = next();
    set.erase(f);
    return ok;
  }
  bool speaks(std::size_t at = 0, std::size_t branch = 0) {
    if (at + 1 == states.size()) return with(kLast, true, [] { return true; });
    if (at >= states.size() || branch == states[at].size()) return false;
    const Branch& b = states[at][branch];
    const auto next = [&] { return speaks(at, branch + 1); };
    return with(b.one, true, [&] { return with(b.other, b.other_set, [&] { return speaks(b.to); }); }) ||
           with(b.one, false, next) || with(b.one, true, [&] { return with(b.other, !b.other_set, next); });
  }
};

}  // namespace

namespace {

using NearWhat = TalkCount::Near::What;
std::array<std::uint32_t, 4> near(const TalkCount& c, bool sought, NearWhat what, std::int64_t of = 0, std::uint32_t how = 0,
                                  std::int32_t with = 0) {
  for (const auto& x : c.near) {
    if (x.what == what && x.sought == sought && x.of == of && x.how == how && x.with == with) return x.n;
  }
  return {};
}
// In the frame, but somebody who is struck keeps still: then no answer brings a line but those behind the key.
std::vector<TalkMachine> quiet(std::vector<TalkState> what, std::int64_t part = 1000) {
  std::vector<TalkMachine> all = framed_with(std::move(what), part);
  constexpr std::size_t kStruck = 2;
  REQUIRE(all[kStruck].number == kTop - 1);
  REQUIRE(all[kStruck].states.size() == 2);
  all[kStruck].states[1] = waits({to(0)});
  return all;
}

}  // namespace

TEST_CASE("the talks' count: where nothing brings a line, what keeps a script from its nearest place to one is told") {
  using Counts = std::array<std::uint32_t, 4>;
  Scripts s;
  SUBCASE("a machine that comes back with 0, where it goes on only with a 1") {
    std::vector<TalkMachine> all = quiet({does({call(7)}, {to(1, is(came_back(), 1)), to(4, no(still_out()))}), tells(100, 10),
                                          tells(200, 11), waits({}), does({back(0)})});
    all.push_back({kTop - 7, {does({back(0)})}});
    s.add(1, std::move(all));
    const TalkCount c = counted_in_the_frame(s);
    CHECK(sought(c, What::Silent)[0] == 1);
    for (const bool all_runs : {false, true}) {
      CAPTURE(all_runs);
      CHECK(near(c, all_runs, NearWhat::Steps, 2) == Counts{1});  // the branch, and the call of the machine that speaks
      CHECK(near(c, all_runs, NearWhat::On, TalkCount::kCalled, 0, 1) == Counts{1, 0, 1, 0});
      CHECK(near(c, all_runs, NearWhat::Stood, 0) == Counts{1});
      CHECK(near(c, all_runs, NearWhat::Own, TalkCount::kCalled, 1, TalkCount::kOther) == Counts{1});
      CHECK(near(c, all_runs, NearWhat::Calls, 6) == Counts{1});
    }
    CHECK(c.near.size() == 10);
  }
  SUBCASE("a machine that calls it and goes on at once") {
    std::vector<TalkMachine> all = quiet({waits({to(1, flag(501)), to(4)}), tells(100, 10), tells(200, 11), waits({}), does({back(0)})}, 0);
    constexpr std::size_t kCaller = 3;
    REQUIRE(all[kCaller].number == kTop - 2);
    all[kCaller].states[1].branches.push_back(to(2));
    s.add(1, std::move(all));
    const TalkCount c = counted_in_the_frame(s);
    CHECK(sought(c, What::Silent)[0] == 1);
    CHECK(near(c, false, NearWhat::Steps, 2) == Counts{1});
    CHECK(near(c, false, NearWhat::On, 15, 4, TalkCount::kOther) == Counts{1, 0, 0, 1});
    CHECK(near(c, false, NearWhat::Callers, TalkCount::kNothing, 4, TalkCount::kOther) == Counts{1});
  }
  SUBCASE("a part that isn't there") {
    std::vector<TalkMachine> all = quiet({waits({to(1)}), tells(100, 10), tells(200, 11), waits({}), does({back(0)})});
    all.back().number = 1001;
    s.add(1, std::move(all));
    const TalkCount c = counted_in_the_frame(s);
    CHECK(sought(c, What::Silent)[0] == 1);
    CHECK(near(c, true, NearWhat::Steps, TalkCount::kNoWay, 0, 3) == Counts{1});
  }
  SUBCASE("words that can't come out so, whatever is known") {
    s.add(1, quiet({waits({to(1, both(is(asks(228), 1), plain(0))), to(4)}), tells(100, 10), tells(200, 11), waits({}), does({back(0)})}));
    const TalkCount c = counted_in_the_frame(s);
    CHECK(near(c, true, NearWhat::Steps, 2, 0, 3) == Counts{1});
    CHECK(near(c, true, NearWhat::On, 228, 0, 1) == Counts{1, 0, 1, 0});
  }
  SUBCASE("a flag that never changes, and a machine that comes back with 0") {
    std::vector<TalkMachine> all = quiet({does({call(7)}, {to(1, both(flag(kFlagAlwaysOff), is(came_back(), 1))), to(4, no(still_out()))}),
                                          tells(100, 10), tells(200, 11), waits({}), does({back(0)})});
    all.push_back({kTop - 7, {does({back(0)})}});
    s.add(1, std::move(all));
    const TalkCount c = counted_in_the_frame(s);
    CHECK(near(c, true, NearWhat::Steps, 2, 0, 1) == Counts{1});
    CHECK(near(c, true, NearWhat::On, 15, 4, TalkCount::kOther) == Counts{1, 0, 1, 0});
    CHECK(near(c, true, NearWhat::On, TalkCount::kCalled, 0, 1) == Counts{1, 0, 1, 0});
  }
  SUBCASE("nothing to say") {
    s.add(1, quiet({waits({to(4)}), waits({}), waits({}), waits({}), does({back(0)})}));
    const TalkCount c = counted_in_the_frame(s);
    CHECK(sought(c, What::Silent)[0] == 1);
    CHECK(near(c, false, NearWhat::Steps, TalkCount::kNoWay, 0, 3) == Counts{1});
    CHECK(near(c, true, NearWhat::Steps, TalkCount::kNoWay, 0, 3) == Counts{1});
    CHECK(c.near.size() == 2);
  }
  SUBCASE("one that finds a line isn't told of") {
    s.add(1, quiet({waits({to(1, flag(501)), to(4)}), tells(100, 10), tells(200, 11), waits({}), does({back(0)})}));
    CHECK(counted_in_the_frame(s).near.empty());
  }
}

TEST_CASE("the talks' count: the search behind the key finds a line in just those talks that have one by their flags") {
  std::mt19937 roll(7);
  const auto one_of = [&](std::uint32_t n) { return static_cast<std::uint32_t>(roll() % n); };
  std::uint32_t with_a_line = 0, without = 0;
  for (const std::size_t states : {3u, 6u, 9u}) {
    Scripts s;
    std::uint32_t speak = 0;
    for (std::uint32_t n = 1; n <= 12; ++n) {
      Guarded g;
      g.states.resize(states);
      const int silent = static_cast<int>(states) + 1;
      std::vector<TalkState> what;
      for (std::size_t at = 0; at + 1 < states; ++at) {
        std::vector<TalkBranch> branches;
        for (int k = 0; k < 3; ++k) {
          Guarded::Branch b;
          b.one = 500 + one_of(20), b.other = 500 + one_of(20), b.other_set = one_of(2) == 1;
          b.to = one_of(2) == 0 ? std::min<std::size_t>(states - 1, at + 1 + one_of(3)) : states;
          const Words other = flag(b.other);
          branches.push_back(to(b.to < states ? static_cast<int>(b.to) : silent, both(flag(b.one), b.other_set ? other : no(other))));
          g.states[at].push_back(b);
        }
        branches.push_back(to(silent));
        what.push_back(waits(std::move(branches)));
      }
      what.push_back(waits({to(static_cast<int>(states), flag(Guarded::kLast)), to(silent)}));
      what.push_back(does({call(5, {plain(100), plain(10)})}, {to(silent, no(still_out()))}));
      what.push_back(does({back(0)}));
      s.add(n, framed_with(std::move(what)));
      speak += g.speaks();
    }
    const TalkCount c = counted_in_the_frame(s);
    CAPTURE(states);
    CHECK(sought(c, What::Silent)[0] == 12);
    CHECK(sought(c, What::Silent)[2] == 0);
    CHECK(sought(c, What::Answers, 0)[0] == speak);
    with_a_line += speak, without += 12 - speak;
  }
  CHECK(with_a_line > 5);
  CHECK(without > 5);
}

TEST_CASE("the talks' count: the search behind the key keeps to its limit, and says so") {
  Scripts s;
  Words many = flag(600);
  for (std::uint32_t f = 601; f < 612; ++f) many = either(std::move(many), flag(f));
  s.add(1, framed_with({waits({to(3, many), to(4)}), waits({}), waits({}), waits({to(4)}), does({back(0)})}));
  const TalkCount c = counted_in_the_frame(s, {.max_sought = 3});
  CHECK(sought(c, What::Silent) == std::array<std::uint32_t, 4>{1, 3, 1, 0});
}

TEST_CASE("the talks' count: two answers that lead on only together are found, and what a script stays at is told") {
  constexpr std::int64_t kThere = 301, kElse = 302, kAsleep = 303, kGone = 304;
  Scripts s;
  std::vector<std::int32_t> rows;
  for (std::uint32_t n = 1; n <= 6; ++n) {
    const auto row = static_cast<std::int32_t>(100 * n);
    // The key is asked for only where the first two are both 0; with a 1 it asks on, and stays there for good.
    s.add(n, {{1, {waits({to(1, both(not_so(kThere), not_so(kAsleep))), to(2, is_so(kThere))}),
                   waits({to(3, asks(kTalkKeyAsked))}),
                   waits({to(4, is(asks(kElse), 40)), to(0, both(is_so(kThere), above(asks(kGone), plain(500))))}),
                   does({says(row)}), waits({})}}});
    rows.push_back(row);
  }
  TalkCountAsk a = ask(rows);
  a.leads.answers = {{kTalkKeyAsked, 0}, {kAsleep, 1}};
  const TalkCount c = count_talks(s.all, a);
  CHECK_FALSE(c.cut_short);
  const auto settled = [&](std::int64_t question) {
    const auto at = std::find_if(c.settled.begin(), c.settled.end(), [&](const auto& x) { return x.question == question; });
    REQUIRE(at != c.settled.end());
    return *at;
  };
  CHECK(settled(kThere).with == 0);
  CHECK(settled(kAsleep).with == 0);
  CHECK(settled(kAsleep).changed);
  CHECK(settled(kTalkKeyAsked).with == 0);
  CHECK(settled(kTalkKeyAsked).scripts == 6);
  CHECK_FALSE(settled(kTalkKeyAsked).changed);
  REQUIRE(stir(c, kTalkKeyAsked, 1) != nullptr);
  CHECK(stir(c, kTalkKeyAsked, 1)->scripts == 6);
  // Those who came to the key are where they should be: nothing is told of them.
  CHECK(std::none_of(c.stays.begin(), c.stays.end(), [](const auto& x) { return x.stir == 0; }));

  // Without a way to the key, what is asked where they stay tells why.
  Scripts lost;
  for (std::uint32_t n = 1; n <= 3; ++n) {
    lost.add(n, {{1, {does({call(0)}, {to(1, done()), to(1, both(is_so(kGone), flag(4000)))}), waits({to(2, asks(kTalkKeyAsked))}), waits({})}},
                 {kTop, {waits({to(1, both(not_so(kThere), is(asks(kElse), 7))), to(1, above(asks(kGone), plain(500)))}), does({back(0)})}}});
  }
  TalkCountAsk b = ask(rows);
  b.leads.answers = {{kTalkKeyAsked, 0}, {kThere, 0}, {kElse, 6}, {kGone, 0}};
  const TalkCount none = count_talks(lost.all, b, {.max_together = 1});
  const auto stays = [&](std::uint32_t calling, std::int64_t question, std::int32_t with, std::size_t column) {
    for (const auto& x : none.stays) {
      if (x.stir == 0 && x.calling == calling && x.question == question && x.with == with) return x.scripts[column];
    }
    return std::uint32_t{0};
  };
  CHECK(stays(0, kThere, 0, 0) == 3);
  CHECK(stays(0, kElse, 7, 0) == 3);
  CHECK(stays(0, kGone, TalkCount::kLarger, 2) == 3);
  CHECK(stays(1, kGone, 1, 0) == 3);
  CHECK(stays(1, 15, TalkCount::kOther, 4) == 3);
  CHECK(std::none_of(none.stays.begin(), none.stays.end(), [](const auto& x) { return x.question == kTalkKeyAsked; }));
  // And with all of them tried together they find it.
  const TalkCount found = count_talks(lost.all, b);
  CHECK(std::any_of(found.settled.begin(), found.settled.end(),
                    [](const auto& x) { return x.question == kTalkKeyAsked && x.scripts == 3; }));
}

TEST_CASE("the talks' count: a script that begins by waiting a part of a second") {
  constexpr std::int64_t kLasts = 103;
  Scripts s;
  for (std::uint32_t n = 1; n <= 3; ++n) {
    s.add(n, {{1, {waits({to(1, invented::with(0x94, asks(kLasts), invented::part(1.5f)))}),
                   waits({to(2, is(asks(kTalkKey), 1))}), does({says(100 * n)})}}});
  }
  const std::vector<std::int32_t> rows{100, 200, 300};
  TalkCountAsk a = ask(rows);
  a.leads.clocks = talk_leads().clocks;
  const TalkCount c = count_talks(s.all, a);
  REQUIRE(c.compared.size() == 2);
  CHECK(c.compared[0].question == kLasts);
  CHECK(c.compared[0].with == TalkCount::kPart);
  CHECK(c.compared[0].scripts == 3);
  REQUIRE(stir(c, kTalkKey, 1) != nullptr);
  CHECK(stir(c, kTalkKey, 1)->scripts == 3);
  CHECK(stir(c, kLasts, 1) == nullptr);  // it has its answer
  // And where it isn't told what counts the time, the answer is looked for above all that the script may mean.
  const TalkCount without = count_talks(s.all, ask({100, 200, 300}));
  CHECK(std::any_of(without.answers.begin(), without.answers.end(),
                    [&](const auto& x) { return x.question == kLasts && x.with == 100; }));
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
  for (const auto& x : c.compared) CHECK((x.with >= TalkCount::kPart && x.with <= 100));
  for (const auto& x : c.near) CHECK((x.with >= TalkCount::kOther && x.with <= 100));
  std::uint32_t each = 0;
  for (const auto& h : c.halts) each += h.stir == 0 && h.flags == 0 ? h.scripts : 0;
  CHECK(each == 60);
}
