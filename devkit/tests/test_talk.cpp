#include <doctest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string_view>
#include <vector>

#include "en/dk/talk.hpp"
#include "en/dk/talk_flags.hpp"
#include "invented_talk.hpp"

using namespace en::dk;
using invented::both;
using invented::Bytes;
using invented::came_back;
using invented::either;
using invented::elsewise;
using invented::fetched;
using invented::flag;
using invented::handed;
using invented::is;
using invented::kept;
using invented::no;
using invented::plain;
using invented::still_out;
using invented::TalkBranch;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;
using invented::Words;

namespace {

constexpr std::uint32_t kFlag = 1'034'509'413;
constexpr std::int64_t kTop = 0x7fff'ffff;

// The n-th machine that others call, and the call.
std::int64_t called(int n) { return kTop - n; }
TalkCall call(int n, std::vector<Words> numbers = {}) {
  return {6, static_cast<std::int32_t>(kTop - n), std::move(numbers)};
}
TalkCall set(const Words& which = plain(kFlag), std::int64_t on = 1) { return {1, 11, {which, plain(on)}}; }
TalkCall back(std::int64_t with) { return {7, -1, {plain(with)}}; }
TalkBranch to(int state, Words words = plain(1)) { return {std::move(words), state}; }
TalkState does(std::vector<TalkCall> calls, std::vector<TalkBranch> branches = {}) {
  return {std::move(branches), std::move(calls)};
}
TalkState asks(std::vector<TalkBranch> branches) { return {std::move(branches)}; }

TalkSteps find(const std::vector<TalkMachine>& machines, const std::vector<std::uint32_t>& wanted = {kFlag},
               const TalkFlagLimits& limits = {}) {
  const Bytes file = invented::talk(machines);
  const auto t = Talk::open(file);
  REQUIRE(t);
  CHECK(t->amiss() == 0);
  return find_talk_steps(*t, wanted, limits);
}
TalkSteps find(std::vector<TalkState> states) { return find({TalkMachine{1, std::move(states)}}); }

using Ask = TalkStep::Ask;
using Asks = std::vector<Ask>;
// The one step there is.
TalkStep one(const TalkSteps& s) {
  REQUIRE(s.steps.size() == 1);
  CHECK(s.steps[0].flag == kFlag);
  CHECK_FALSE(s.cut_short);
  CHECK(s.odd == 0);
  return s.steps[0];
}

void put_u64(Bytes& b, std::size_t at, std::uint64_t n) {
  for (std::size_t i = 0; i < 8; ++i) b[at + i] = static_cast<std::byte>(static_cast<std::uint8_t>(n >> (8 * i)));
}

}  // namespace

TEST_CASE("a talk script: machines, states, branches, calls and numbers") {
  const Bytes file = invented::talk(
      {{1, {does({set()}, {{plain(1), 1, {back(3)}, {to(0, flag(7)), to(1)}}}), {{}, {}, {back(1)}, {set(), back(2)}}}},
       {called(4), {asks({}), asks({to(0)})}, 1}});
  CHECK(looks_like_talk(file));
  const auto head = talk_head(file);
  REQUIRE(head.size() == 27);
  CHECK(head[7] == 0x48);
  const auto t = Talk::open(file);
  REQUIRE(t);
  CHECK(t->version() == 3);
  CHECK(t->amiss() == 0);
  CHECK(t->copies() == 2);
  REQUIRE(t->machines().size() == 2);
  CHECK(t->machines()[0].number == 1);
  CHECK(t->machines()[0].states.count == 2);
  CHECK(t->machines()[1].number == called(4));
  CHECK(t->machines()[1].begins == 3);
  REQUIRE(t->states().size() == 4);
  const Talk::State& s = t->states()[0];
  REQUIRE(s.begins.count == 1);
  CHECK(t->calls()[s.begins.first].bank == 1);
  CHECK(t->calls()[s.begins.first].numbers.count == 2);
  REQUIRE(s.branches.count == 1);
  const Talk::Branch& b = t->branches()[t->ways_on()[s.branches.first]];
  CHECK(b.to == 1);
  CHECK(b.calls.count == 1);
  REQUIRE(b.within.count == 2);
  CHECK(t->branches()[t->ways_on()[b.within.first]].to == 0);
  CHECK(t->branches()[t->ways_on()[b.within.first + 1]].to == 1);
  CHECK(b.words.size() == 2);
  CHECK(t->states()[1].lasts.count == 2);
  CHECK(t->states()[1].ends.count == 1);
}

TEST_CASE("a talk script that isn't whole, or isn't of this form") {
  const Bytes file = invented::talk({{1, {does({set()}, {to(1, flag(7))}), asks({})}}});
  for (std::size_t n = 0; n < file.size(); ++n) {
    const auto cut = Talk::open(std::span(file).first(n));
    REQUIRE_FALSE(cut);
    CHECK(cut.error().kind == FaultKind::Malformed);
  }
  Bytes other = file;
  other[1] = std::byte{'S'}, other[2] = std::byte{'S'};
  CHECK(looks_like_talk(other));
  CHECK(Talk::open(other).error().kind == FaultKind::Unsupported);
  other = file, other[0x2c] = std::byte{0x24};
  CHECK(Talk::open(other).error().kind == FaultKind::Unsupported);
  other = file, other[0] = std::byte{'x'};
  CHECK(Talk::open(other).error().kind == FaultKind::Malformed);
  CHECK(talk_head(other).empty());
  // a count that the machines don't come to, and a branch to a state that isn't there
  other = file, other[0x3c + 4] = std::byte{9};
  REQUIRE(Talk::open(other));
  CHECK(Talk::open(other)->amiss() == 1);
  CHECK(Talk::open(other)->differs() == 1u << 6);
  constexpr std::size_t kStates = 0x6c + 0x48 + 0x20, kBranch = kStates + 3 * 0x48;
  other = file, put_u64(other, kBranch, 5);
  REQUIRE(Talk::open(other));
  CHECK(Talk::open(other)->amiss() == 1);
  CHECK(Talk::open(other)->differs() == 1u << (Talk::kMayDiffer - 1));
  // behind the states, one that isn't the first again: other calls, no branch, another branch, a list past the end
  constexpr std::size_t kCopy = kStates + 2 * 0x48;
  const auto place = [&](std::size_t at) {
    std::uint64_t n = 0;
    for (std::size_t i = 8; i-- > 0;) n = n << 8 | std::to_integer<std::uint64_t>(file[at + i]);
    return n;
  };
  REQUIRE(place(kCopy + 16) == 1);
  for (const auto& [at, n] : {std::pair{kCopy + 32, std::uint64_t{0}}, std::pair{kCopy + 16, std::uint64_t{0}},
                              std::pair{std::size_t{0x6c} + place(kCopy + 8), std::uint64_t{0}},
                              std::pair{kCopy + 8, ~std::uint64_t{0}}}) {
    other = file, put_u64(other, at, n);
    const auto t = Talk::open(other);
    REQUIRE(t);
    CHECK(t->copies() == 0);
    CHECK(t->states().size() == 2);
    CHECK(t->differs() == (1u << 4 | 1u << 8));
  }
  // places and counts past the end
  for (const std::size_t at : {std::size_t{0x6c + 24}, std::size_t{0x6c + 32}, std::size_t{0x6c + 0x48 + 8},
                               std::size_t{0x6c + 0x48 + 24}, kStates + 8, kStates + 24, kBranch + 40, kBranch + 48}) {
    for (const std::uint64_t n : {std::uint64_t{file.size()}, ~std::uint64_t{0}, ~std::uint64_t{0} / 2}) {
      other = file, put_u64(other, at, n);
      REQUIRE_FALSE(Talk::open(other));
    }
  }
  TalkLimits few;
  few.max_states = 1;
  CHECK(Talk::open(file, few).error().kind == FaultKind::TooLarge);
  few = {}, few.max_calls = 1;
  CHECK(Talk::open(file, few).error().kind == FaultKind::TooLarge);
  few = {}, few.max_branches = 0;
  CHECK(Talk::open(file, few).error().kind == FaultKind::TooLarge);
}

TEST_CASE("a talk's flag is set or cleared, and what is asked on the way") {
  SUBCASE("nothing") {
    const TalkStep s = one(find({does({set()})}));
    CHECK(s.on);
    CHECK(s.ways == 1);
    CHECK(s.asks.empty());
  }
  SUBCASE("cleared") { CHECK_FALSE(one(find({does({set(plain(kFlag), 0)})})).on); }
  SUBCASE("as the state ends, while it lasts, and on a branch") {
    CHECK(one(find({TalkState{{}, {}, {set()}, {}}})).on);
    CHECK(one(find({TalkState{{}, {}, {}, {set()}}})).on);
    const TalkStep s = one(find({asks({{flag(7), 1, {set()}}}), asks({})}));
    CHECK(s.asks == Asks{{7, 1, 0}});
  }
  SUBCASE("a flag that has to be set, or clear") {
    for (const auto& [words, wanted] :
         std::vector<std::pair<Words, Ask>>{{flag(7), {7, 1, 0}},
                                            {no(flag(7)), {7, 0, 1}},
                                            {is(flag(7), 1), {7, 1, 0}},
                                            {is(flag(7), 0), {7, 0, 1}},
                                            {no(is(flag(7), 0)), {7, 1, 0}},
                                            {invented::with(0x95, plain(1), flag(7)), {7, 1, 0}},
                                            {invented::with(0x96, flag(7), plain(1)), {7, 0, 1}},
                                            {invented::with(0x94, flag(7), plain(0)), {7, 1, 0}},
                                            {invented::with(0x93, plain(0), flag(7)), {7, 1, 0}},
                                            {invented::with(0x91, flag(7), plain(0)), {7, 0, 1}},
                                            {both(flag(7), elsewise()), {7, 1, 0}},
                                            {flag(invented::with(0x8c, plain(5), plain(2))), {7, 1, 0}}}) {
      CHECK(one(find({asks({to(1, words)}), does({set()})})).asks == Asks{wanted});
    }
  }
  SUBCASE("a branch comes after those that weren't taken") {
    const TalkStep s = one(find({asks({to(1, flag(7)), to(1, flag(8)), to(2)}), asks({}), does({set()})}));
    CHECK(s.ways == 1);
    CHECK(s.asks == Asks{{7, 0, 1}, {8, 0, 1}});
  }
  SUBCASE("two ways, and one that needs no more than the other") {
    const TalkStep s = one(find({asks({to(1, either(flag(7), flag(8)))}), does({set()})}));
    CHECK(s.ways == 2);
    CHECK(s.asks == Asks{{7, 1, 0}, {8, 2, 0}});
    CHECK(one(find({asks({to(1, flag(7)), to(1)}), does({set()})})).asks.empty());
  }
  SUBCASE("something that isn't a flag's leaves the way open") {
    const TalkStep s = one(find({asks({to(1, either(flag(7), elsewise()))}), does({set()})}));
    CHECK(s.ways == 1);
    CHECK(s.asks.empty());
  }
  SUBCASE("what never comes out is no way") {
    const TalkSteps s = find({asks({to(1, plain(0)), to(1, both(flag(7), no(flag(7))))}), does({set()})});
    CHECK(s.steps.empty());
  }
  SUBCASE("a flag may change while a state waits, and can't while it doesn't") {
    const auto between = [](Words words) {
      return find({asks({to(1, flag(7)), to(3)}), asks({to(2, std::move(words))}),
                   asks({to(3, flag(7)), to(4, no(flag(7)))}), asks({}), does({set()})});
    };
    CHECK(between(plain(1)).steps.empty());
    CHECK(one(between(elsewise())).asks == Asks{{7, 0, 1}});
  }
  SUBCASE("branches within a branch") {
    const TalkStep s =
        one(find({asks({{flag(7), -1, {}, {to(1, flag(8)), to(2, flag(9))}}}), asks({}), does({set()})}));
    CHECK(s.asks == Asks{{7, 1, 0}, {8, 0, 1}, {9, 1, 0}});
  }
  SUBCASE("round again isn't followed") {
    const TalkStep s = one(find({asks({to(1, flag(7)), to(2, elsewise())}), does({set()}, {to(0)}), asks({to(0)})}));
    CHECK(s.ways == 1);
    CHECK(s.asks == Asks{{7, 1, 0}});
  }
  SUBCASE("words kept for the branches after") {
    const TalkStep s =
        one(find({asks({to(1, both(kept(2, flag(7)), flag(8))), to(2, fetched(2))}), asks({}), does({set()})}));
    CHECK(s.asks == Asks{{7, 1, 0}, {8, 0, 1}});
  }
}

TEST_CASE("machines of a talk call each other") {
  const TalkMachine helper{
      called(5), {asks({to(1, is(flag(handed(0)), 0)), to(2)}), does({set(handed(0))}, {to(2)}), does({back(1)})}};
  SUBCASE("with the flag to set") {
    const TalkSteps s = find(
        {{1, {asks({to(1, flag(7)), to(2)}), does({call(5, {plain(kFlag)})}), does({call(5, {plain(9)})})}}, helper});
    CHECK(s.calls == 2);
    CHECK(s.lost == 0);
    CHECK(s.begun == 1);
    CHECK(s.sets == 2);
    CHECK(one(s).asks == Asks{{7, 1, 0}, {kFlag, 0, 1}});
  }
  SUBCASE("with a flag that can't be known") {
    const TalkSteps s = find({{1, {does({call(5, {elsewise()})})}}, helper});
    CHECK(s.steps.empty());
    CHECK(s.unsettled == 1);
  }
  SUBCASE("and go by what one comes back with") {
    const TalkMachine asked{
        called(0), {asks({to(1, flag(7)), to(2, flag(8)), to(3)}), does({back(0)}), does({back(1)}), does({back(2)})}};
    const auto after = [&](Words words) {
      return find({{1, {does({call(0)}, {to(1, std::move(words))}), does({set()})}}, asked});
    };
    CHECK(one(after(is(came_back(), 1))).asks == Asks{{7, 0, 1}, {8, 1, 0}});
    CHECK(one(after(no(came_back()))).asks == Asks{{7, 1, 0}});
    CHECK(one(after(is(came_back(), 2))).asks == Asks{{7, 0, 1}, {8, 0, 1}});
    CHECK(after(is(came_back(), 5)).steps.empty());
    CHECK(one(after(plain(1))).asks.empty());
    // It is done on any way that it comes back on, and while it is still at it nothing is said of them.
    CHECK(one(after(no(still_out()))).asks.empty());
    const TalkMachine once{called(0), {asks({to(1, both(flag(7), flag(8)))}), does({back(0)})}};
    const TalkSteps after_once = find({{1, {does({call(0)}, {to(1, no(still_out()))}), does({set()})}}, once});
    CHECK(one(after_once).asks == Asks{{7, 1, 0}, {8, 1, 0}});
    CHECK(one(after(still_out())).asks.empty());
    const TalkMachine twice{
        1, {does({call(0)}, {to(1, is(came_back(), 1)), to(2, is(came_back(), 0)), to(3, elsewise())}), does({}),
            does({}), does({set()})}};
    CHECK(one(find({twice, asked})).asks.empty());
    // Called by one that isn't there: then it may have come back with anything.
    const TalkSteps lost =
        find({{1, {does({call(5)}, {to(1, is(came_back(), 1)), to(1, no(still_out()))}), does({set()})}},
              {called(4), {asks({})}}});
    CHECK(one(lost).asks.empty());
  }
  SUBCASE("one that nothing calls begins by itself") {
    const TalkSteps s = find({{1, {asks({})}}, {1000, {does({set()})}}});
    CHECK(s.begun == 2);
    CHECK(one(s).ways == 1);
  }
  SUBCASE("one that isn't there") {
    const TalkSteps s = find({{1, {does({call(5), call(6, {plain(3)}), set()})}}, {called(5), {asks({})}}});
    CHECK(s.calls == 2);
    CHECK(s.lost == 1);
    CHECK(one(s).ways == 1);
  }
  SUBCASE("in a circle") {
    const TalkSteps s =
        find({{1, {does({call(1)})}}, {called(1), {does({set(), call(2)})}}, {called(2), {does({call(1)})}}});
    CHECK(s.cut_short);
    REQUIRE(s.steps.size() == 1);
    // and with a number that grows
    const TalkSteps t = find({{1, {does({call(1, {plain(1)})})}},
                              {called(1), {does({call(1, {invented::with(0x8c, handed(0), plain(1))}), set()})}}});
    CHECK(t.cut_short);
    CHECK(t.steps.size() == 1);
  }
  SUBCASE("the other ways to tell which") {
    constexpr std::int64_t kOthers = kTop + 1;
    for (const auto& [first, by] : std::vector<std::pair<std::int64_t, std::int64_t>>{{0, 1}, {kOthers, -1}, {0, -1}}) {
      const auto number = [&](std::int64_t n) { return first + by * n; };
      const TalkMachine main{number(900), {does({{6, 901, {}}, {6, 902, {}}})}};
      const TalkSteps s = find({main, {number(901), {asks({})}}, {number(902), {does({set()})}}});
      CHECK(s.lost == 0);
      CHECK(one(s).ways == 1);
    }
  }
}

TEST_CASE("only so much of a talk is told") {
  SUBCASE("more flags than a caller wants to hear of") {
    std::vector<TalkState> states;
    for (int i = 0; i < 9; ++i) states.push_back(asks({to(i + 1, flag(100 + i))}));
    states.push_back(does({set()}));
    const std::vector<TalkMachine> talk{{1, states}};
    const TalkStep s = one(find(talk));
    CHECK(s.too_many);
    CHECK(s.ways == 0);
    CHECK(s.asks.empty());
    TalkFlagLimits besides;
    besides.wanted_besides = true;
    CHECK(one(find(talk, {kFlag, 104}, besides)).asks.size() == 9);
    CHECK(one(find(talk, {kFlag}, besides)).too_many);
  }
  SUBCASE("more ways than are followed: what all of them need") {
    // seventeen ways, each by a flag of its own, and 7 on all of them
    Words any = flag(100);
    for (int i = 1; i < 17; ++i) any = either(any, flag(100 + i));
    TalkFlagLimits many;
    many.max_asks = 64;
    const TalkStep s = one(find({{1, {asks({to(1, flag(7))}), asks({to(2, any)}), does({set()})}}}, {kFlag}, many));
    CHECK(s.ways == 0);
    REQUIRE(s.asks.size() == 18);
    CHECK(s.asks[0] == Ask{7, 1, 0});
    for (std::size_t i = 1; i < s.asks.size(); ++i) CHECK((s.asks[i].set | s.asks[i].clear) == 0);
  }
  SUBCASE("each once, no flag 0, and none that wasn't asked about") {
    CHECK(find({does({set(), set(), set(plain(8))})}).steps.size() == 1);
    CHECK(find({{1, {does({set(plain(0))})}}}, {0, kFlag}).steps.empty());
    const TalkSteps s = find({does(
        {{1, 12, {plain(kFlag)}}, {1, 12, {plain(5)}}, {1, 11, {plain(kFlag)}}, {1, 11, {plain(kFlag), plain(2)}}})});
    CHECK(s.steps.empty());
    CHECK(s.elsewhere == 2);
    CHECK(s.takers == decltype(s.takers){{{1, 11}, 1}, {{1, 12}, 1}});
    CHECK(s.unsettled == 1);
  }
  SUBCASE("what else asks the game about one of the flags") {
    const auto other = [](std::int64_t what, Words n) { return Words{invented::with(0x85, plain(what), n)}; };
    const TalkSteps s =
        find({asks({to(1, other(16, plain(kFlag))), to(1, other(16, plain(5))), to(1, other(17, plain(kFlag)))}),
              asks({to(0, invented::with(0x86, plain(16), invented::with(0xa6, plain(kFlag), plain(1))))})});
    CHECK(s.odd == 0);
    CHECK(s.elsewhere == 3);
    CHECK(s.takers == decltype(s.takers){{{0, 16}, 2}, {{0, 17}, 1}});
  }
  SUBCASE("a machine that sets the same flag in many places") {
    // Each place asks one flag more than the one before. The ones that ask most are told as one when there are too many
    // places, and none of these would be told anyway.
    std::vector<TalkState> states{asks({})};
    for (int i = 0; i < 40; ++i) {
      states[0].branches.push_back(to(i + 1, flag(100 + i)));
      states.push_back(does({set()}));
    }
    const TalkSteps s = find(states);
    CHECK_FALSE(s.cut_short);
    CHECK(s.steps.size() == 9);
    CHECK(std::count_if(s.steps.begin(), s.steps.end(), [](const TalkStep& t) { return t.too_many; }) == 1);
    for (std::size_t n = 1; n <= 8; ++n) {
      CHECK(std::count_if(s.steps.begin(), s.steps.end(), [&](const TalkStep& t) { return t.asks.size() == n; }) == 1);
    }
    // And two places that ask the same are one.
    CHECK(find({asks({to(1, flag(100)), to(2)}), does({set()}, {to(2)}), does({set()})}).steps.size() == 2);
    CHECK(find({asks({to(1, flag(100)), to(3)}), does({set(), set()}, {to(2)}), does({set()}), {}}).steps.size() == 1);
  }
  SUBCASE("the limits") {
    std::vector<TalkState> states;
    for (int i = 0; i < 40; ++i) states.push_back(does({set(plain(kFlag + i % 5))}, {to(i + 1, elsewise())}));
    states.push_back(asks({}));
    TalkFlagLimits few;
    few.max_steps = 3;
    const std::vector<std::uint32_t> wanted{kFlag, kFlag + 1, kFlag + 2, kFlag + 3, kFlag + 4};
    const TalkSteps s = find({{1, states}}, wanted, few);
    CHECK(s.cut_short);
    CHECK(s.steps.size() == 3);
    few = {}, few.max_work = 50;
    CHECK(find({{1, states}}, wanted, few).cut_short);
    CHECK(find({{1, states}}, wanted).steps.size() == 5);
  }
}

TEST_CASE("every flag of a talk, in the order of the script") {
  using Does = TalkFlag::Does;
  const auto list = [](const std::vector<TalkMachine>& machines, const TalkFlagLimits& limits = {}) {
    const Bytes file = invented::talk(machines);
    const auto t = Talk::open(file);
    REQUIRE(t);
    return list_talk_flags(*t, limits);
  };
  const auto raw = [](std::initializer_list<int> bytes) {
    Words w;
    for (const int b : bytes) w.bytes.push_back(static_cast<std::byte>(b));
    return w;
  };
  // A helper that asks a flag it is handed and sets the next one; a loop; and one flag cleared and set.
  const TalkMachine helper{called(1), {asks({{flag(handed(0)), 1, {set(handed(1))}}, to(1)}), does({back(1)})}};
  const std::vector<TalkState> states = {
      asks({{flag(7), 1, {set(plain(8))}}, to(2, both(flag(9), flag(7)))}),
      does({call(1, {plain(20), plain(21)}), set(plain(8), 0)}, {to(0, flag(10)), to(2)}),
      does({call(1, {plain(20), plain(22)}), set(plain(8)), {1, 47, {plain(99)}}, set(elsewise())})};
  const TalkFlags f = list({{1, states}, helper});
  CHECK(f.flags == std::vector<TalkFlag>{{7, Does::Asks}, {8, Does::Sets}, {9, Does::Asks}, {20, Does::Asks},
                                         {21, Does::Sets}, {8, Does::Clears}, {10, Does::Asks}, {22, Does::Sets}});
  CHECK((f.read.steps.empty() && f.read.unsettled == 1 && f.read.odd == 0 && !f.read.cut_short));
  // A flag that stands where no way leads for another flag's sake is listed all the same.
  const TalkFlags apart = list({{1, {asks({to(1, flag(7))}), asks({to(2, no(flag(7)))}), does({set(plain(8))})}}});
  CHECK(apart.flags == std::vector<TalkFlag>{{7, Does::Asks}, {8, Does::Sets}});
  // The number in some flags: the first of them and how many. With anything else it isn't taken for one.
  const auto number_in = [&](int bits) { return raw({47 + 64, 0x82, 0x10, 0x27, 0, 0, bits + 64, 0x86}); };
  CHECK(list({{1, {asks({to(1, is(number_in(3), 2))}), asks({})}}}).flags == std::vector<TalkFlag>{{10'000, Does::Counts}});
  CHECK(list({{1, {asks({to(1, is(number_in(33), 2))}), asks({})}}}).flags.empty());
  CHECK(list({{1, {asks({to(1, is(number_in(0), 2))}), asks({})}}}).flags.empty());
  const TalkFlags few = list({{1, states}, helper}, {.max_steps = 3});
  CHECK((few.flags.size() == 3 && few.read.cut_short));
}

TEST_CASE("words that don't come out") {
  const auto raw = [](std::initializer_list<int> bytes) {
    Words w;
    for (const int b : bytes) w.bytes.push_back(static_cast<std::byte>(b));
    return w;
  };
  const std::vector<std::pair<Words, int>> odd{
      {raw({}), 0xa1},           {raw({0x41, 0x41}), 0xa1}, {raw({0x95}), 0x95}, {raw({0x41, 0x95}), 0x95},
      {raw({0x82, 1, 2}), 0x82}, {raw({0x83}), 0x83},       {raw({0xff}), 0xff}, {raw({0x85}), 0x85},
      {raw({0xb8}), 0xb8},       {raw({0x9a}), 0x9a},       {raw({0xa7}), 0xa7}, {raw({0xa5, 0x41, 0x00}), 0xa5}};
  for (const auto& [bad, stops] : odd) {
    const TalkSteps s = find({asks({to(1, bad)}), does({set()})});
    CHECK(s.odd == 1);
    CHECK(s.steps.size() == 1);  // it may be so, or not
    CHECK(s.odd_at == decltype(s.odd_at){{static_cast<std::uint8_t>(stops), 1}});
  }
  // numbers with a point, a text, and the two bytes that change nothing
  for (const Words& good :
       {raw({0x80, 0, 0, 0x80, 0x3f}), raw({0x81, 0, 0, 0, 0, 0, 0, 0xf0, 0x3f}), raw({0xa5, 0x41, 0, 0x42, 0, 0, 0}),
        raw({0x41, 0xa6}), raw({0x41, 0xb7, 0x41, 0x98}), raw({0x41, 0xa1, 0xff}), raw({0xb9}), raw({0x3f, 0x8d})}) {
    const TalkSteps s = find({asks({to(1, good), to(2)}), does({set()}), asks({})});
    CHECK(one(s).asks.empty());
  }
}

// Made-up talks, gone through once by the reader and once state by state for every state of their flags.
TEST_CASE("the ways to a step of a talk are those that lead there") {
  constexpr int kFlags = 4;
  std::mt19937 rng(20'261'224);
  const auto pick = [&](int below) { return static_cast<int>(rng() % static_cast<unsigned>(below)); };

  struct Expr {
    int kind = 0, flag = 0;  // 0 a flag, 1 and, 2 or, 3 not, 4 true, 5 what the machine came back with is `flag`
    std::vector<Expr> of;
  };
  struct Go {
    Expr when;
    int to;
  };
  struct S {
    std::vector<Go> go;
    int sets = -1, calls = -1, gives = -1;
  };
  using M = std::vector<S>;

  const auto expr = [&](auto&& self, int depth, bool back) -> Expr {
    const int k = pick(depth > 0 ? 6 : 1);
    if (back && pick(2) == 0) return {5, pick(3), {}};
    if (k == 1 || k == 2) return {k, 0, {self(self, depth - 1, back), self(self, depth - 1, back)}};
    if (k == 3) return {3, 0, {self(self, depth - 1, back)}};
    return {0, pick(kFlags), {}};
  };
  const auto words = [&](auto&& self, const Expr& e) -> Words {
    switch (e.kind) {
      case 0: return pick(2) == 0 ? flag(100 + e.flag) : is(flag(100 + e.flag), 1);
      case 1: return both(self(self, e.of[0]), self(self, e.of[1]));
      case 2: return either(self(self, e.of[0]), self(self, e.of[1]));
      case 3: return no(self(self, e.of[0]));
      case 4: return plain(1);
      default: return is(came_back(), e.flag);
    }
  };
  const auto so = [](auto&& self, const Expr& e, unsigned flags, int back) -> bool {
    switch (e.kind) {
      case 0: return (flags >> e.flag & 1u) != 0;
      case 1: return self(self, e.of[0], flags, back) && self(self, e.of[1], flags, back);
      case 2: return self(self, e.of[0], flags, back) || self(self, e.of[1], flags, back);
      case 3: return !self(self, e.of[0], flags, back);
      case 4: return true;
      default: return back == e.flag;
    }
  };

  int compared = 0, several = 0;
  for (int round = 0; round < 400; ++round) {
    // Machines only call those after them, so none waits for itself.
    const int machines = 1 + pick(3);
    std::vector<M> all;
    for (int m = 0; m < machines; ++m) {
      M states(static_cast<std::size_t>(2 + pick(5)));
      const int count = static_cast<int>(states.size());
      for (int s = 0; s < count; ++s) {
        S& state = states[static_cast<std::size_t>(s)];
        if (pick(3) == 0) state.sets = pick(3);
        if (m + 1 < machines && pick(3) == 0) state.calls = m + 1 + pick(machines - m - 1);
        if (s + 1 == count) {
          state.gives = pick(3);
          continue;
        }
        const int branches = pick(3);
        for (int b = 0; b <= branches; ++b) {
          // onwards, or round to the first
          const int to = pick(6) == 0 ? 0 : s + 1 + pick(count - s - 1);
          state.go.push_back({b == branches ? Expr{4, 0, {}} : expr(expr, 2, state.calls >= 0), to});
        }
      }
      all.push_back(std::move(states));
    }
    std::vector<TalkMachine> talk;
    for (int m = 0; m < machines; ++m) {
      TalkMachine out{m == 0 ? 1 : called(m), {}};
      for (const S& s : all[static_cast<std::size_t>(m)]) {
        TalkState state;
        if (s.sets >= 0) state.begins.push_back(set(plain(kFlag + s.sets)));
        if (s.calls >= 0) state.begins.push_back(call(s.calls));
        if (s.gives >= 0) state.begins.push_back(back(s.gives));
        for (const Go& g : s.go) state.branches.push_back(to(g.to, words(words, g.when)));
        out.states.push_back(std::move(state));
      }
      talk.push_back(std::move(out));
    }
    const TalkSteps found = find(talk, {kFlag, kFlag + 1, kFlag + 2});
    CHECK(found.odd == 0);
    CHECK_FALSE(found.cut_short);

    std::set<int> reached_ever;
    for (unsigned flags = 0; flags < (1u << kFlags); ++flags) {
      std::set<int> reached;
      const auto run = [&](auto&& self, int m) -> int {  // what it comes back with; -1 when it goes round for good
        const M& states = all[static_cast<std::size_t>(m)];
        std::set<int> been;
        for (int s = 0; been.insert(s).second;) {
          const S& state = states[static_cast<std::size_t>(s)];
          if (state.sets >= 0) reached.insert(state.sets);
          int back = 9;
          if (state.calls >= 0 && (back = self(self, state.calls)) < 0) return -1;
          if (state.gives >= 0) return state.gives;
          s = std::find_if(state.go.begin(), state.go.end(), [&](const Go& g) {
                return so(so, g.when, flags, back);
              })->to;
        }
        return -1;
      };
      bool roots = true;
      for (int m = 0; m < machines; ++m) {
        for (const M& other : all) {
          roots = roots && std::none_of(other.begin(), other.end(), [&](const S& s) { return s.calls == m; });
        }
        if (roots || m == 0) run(run, m);
        roots = true;
      }
      std::set<int> told;
      for (const TalkStep& s : found.steps) {
        REQUIRE(s.ways > 0);
        several += s.ways > 1 ? 1 : 0;
        for (std::uint32_t w = 0; w < s.ways; ++w) {
          if (std::all_of(s.asks.begin(), s.asks.end(), [&](const Ask& a) {
                const bool is_set = (flags >> (a.flag - 100) & 1u) != 0;
                return is_set ? (a.clear >> w & 1u) == 0 : (a.set >> w & 1u) == 0;
              })) {
            told.insert(static_cast<int>(s.flag - kFlag));
          }
        }
      }
      // A machine that is called takes time, and a flag may change in it: then more may be so than here, never less.
      CHECK(std::includes(told.begin(), told.end(), reached.begin(), reached.end()));
      if (machines == 1) CHECK(told == reached);
      ++compared;
    }
  }
  CHECK(compared == 400 * 16);
  CHECK(several > 100);
}
