#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/talk.hpp"
#include "en/dk/talk_choices.hpp"
#include "invented_talk.hpp"
#include "talk_calls.hpp"

// Talks made up here, with calls and questions whose numbers are made up as well.
using namespace en::dk;
using invented::both;
using invented::Bytes;
using invented::came_back;
using invented::either;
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

using Leads = TalkChoices::Leads;
using List = TalkChoices::List;
using Row = TalkChoices::Row;

constexpr std::int32_t kSays = 77, kOffers = 61, kClears = 62, kBox = 63, kBuys = 70, kSells = 71;
constexpr std::int32_t kCommon = 80, kGives = 81;  // one that every script has, and one that does something
constexpr std::int32_t kIf = 5;
constexpr std::int64_t kChosen = 205, kYesNo = 206, kNear = 201, kTalkKey = 202, kSpoken = 203;
constexpr std::int64_t kHas = 210, kRank = 211;  // what the player has: that isn't known
constexpr std::uint8_t kAtLeast = 0x92, kBelow = 0x93, kAbove = 0x94;
constexpr std::int64_t kTop = 0x7fff'ffff;

std::int64_t called(int n) { return kTop - n; }
TalkCall call(int n, std::vector<Words> numbers = {}) { return {6, static_cast<std::int32_t>(kTop - n), std::move(numbers)}; }
TalkCall set(std::int64_t which, std::int64_t on = 1) { return {1, 11, {plain(which), plain(on)}}; }
TalkCall back(std::int64_t with) { return {7, -1, {plain(with)}}; }
TalkCall says(std::int64_t line) { return {1, kSays, {plain(line), plain(-1)}}; }
TalkCall does(std::int32_t kind, std::vector<Words> numbers = {}) { return {1, kind, std::move(numbers)}; }
Words asks(std::int64_t question) { return invented::ask(question); }
Words chosen(std::int64_t n) { return is(asks(kChosen), n); }
TalkCall offers(std::int64_t answer, std::int64_t text) { return {1, kOffers, {plain(answer), plain(text), plain(-1)}}; }
TalkCall clears() { return {1, kClears}; }
TalkCall box(std::int64_t text) { return {1, kBox, {plain(7), plain(text), plain(3), plain(4), plain(2)}}; }
TalkCall opens(std::int32_t kind, std::int64_t first, std::int64_t last) { return {1, kind, {plain(first), plain(last)}}; }
TalkCall only_if(const Words& words, TalkCall c) {
  c.bank = kIf;
  c.numbers.insert(c.numbers.begin(), words);
  return c;
}
TalkBranch to(int state, Words words = plain(1)) { return {std::move(words), state}; }
TalkBranch ends(Words words, std::vector<TalkCall> calls) { return {std::move(words), -1, std::move(calls)}; }
TalkState state(std::vector<TalkCall> calls, std::vector<TalkBranch> branches = {}) { return {std::move(branches), std::move(calls)}; }
TalkState waits(std::vector<TalkBranch> branches) { return {std::move(branches)}; }
// The list is closed: something that the player does.
Words closed() { return is(asks(kSpoken), 1); }

using Flags = std::map<std::uint32_t, bool>;
TalkNow now(Flags flags) {
  TalkNow n;
  n.flag = [flags = std::move(flags)](std::uint32_t f) -> std::optional<bool> {
    const auto at = flags.find(f);
    return at == flags.end() ? std::nullopt : std::optional(at->second);
  };
  n.passing = {kNear, kTalkKey, kSpoken};
  n.says_bank = 1, n.says_kind = kSays, n.if_bank = kIf;
  n.choices = {{kChosen, 1, kOffers, kClears, {}}, {kYesNo, 1, kBox, 0, {1, 2}}};
  n.opens = {kBuys, kSells}, n.common = {kCommon};
  return n;
}
TalkChoices choices(const std::vector<TalkMachine>& machines, const TalkNow& n, const TalkChoiceLimits& limits = {}) {
  const Bytes file = invented::talk(machines);
  const auto t = Talk::open(file);
  REQUIRE(t);
  CHECK(t->amiss() == 0);
  return talk_choices(*t, n, limits);
}
TalkChoices choices(const std::vector<TalkMachine>& machines, Flags flags = {}, const TalkChoiceLimits& limits = {}) {
  const TalkChoices out = choices(machines, now(std::move(flags)), limits);
  CHECK(!out.cut_short);
  return out;
}

using Needs = std::set<std::uint32_t>;
// The answers of a list, those that aren't sure with a "?" behind.
std::string answers(const List& l) {
  std::string out;
  for (const Row& r : l.rows) out += (out.empty() ? "" : " ") + std::to_string(r.answer) + (r.sure ? "" : "?");
  return out;
}
const Row& row(const List& l, std::int64_t answer) {
  const auto at = std::find_if(l.rows.begin(), l.rows.end(), [&](const Row& r) { return r.answer == answer; });
  REQUIRE(at != l.rows.end());
  return *at;
}
// Every row of `some`, or every sure one, is among those of `all`, and is sure there as well.
bool only_these(const TalkChoices& some, const TalkChoices& all, bool sure) {
  std::set<std::array<std::int64_t, 3>> there;
  for (const List& l : all.lists) {
    for (const Row& r : l.rows) {
      if (!sure || r.sure) there.insert({l.question, r.answer, r.text.value_or(-1)});
    }
  }
  return std::all_of(some.lists.begin(), some.lists.end(), [&](const List& l) {
    return std::all_of(l.rows.begin(), l.rows.end(), [&](const Row& r) {
      return (sure && !r.sure) || there.contains({l.question, r.answer, r.text.value_or(-1)});
    });
  });
}
// Machine 2 of these, called by none now: the first begins it as part 1000 and waits until it is over.
constexpr std::int32_t kBegins = 90, kOver = 91;
constexpr std::int64_t kThere = 220, kLast = 221;
std::vector<TalkMachine> in_a_part(std::vector<TalkMachine> all, bool by_the_way) {
  TalkState& calls = all[0].states[1];
  const TalkCall begins = does(kBegins, {plain(1000)});
  calls = by_the_way ? waits({to(0, is(asks(kLast), 1000))}) : state({begins}, {to(0, is(asks(kLast), 1000))});
  Words there = both(is(asks(kTalkKey), 1), is(invented::ask(kThere, plain(1000)), 1));
  all[0].states[0] = waits({to(1, std::move(there))});
  if (by_the_way) all[0].states[0].branches[0].calls = {begins};
  all.push_back({1000, {state({call(2)}, {to(1, no(still_out()))}), state({does(kOver, {plain(1000)}), back(0)})}});
  return all;
}
TalkNow with_parts(TalkNow n) {
  n.parts = {.begins = kBegins, .over = kOver, .there = kThere, .last = kLast};
  n.passing.push_back(kLast), n.common.insert(n.common.end(), {kBegins, kOver});
  return n;
}
Row sure(std::int64_t answer, std::int64_t text, Leads leads) { return {answer, text, true, {}, {}, leads}; }

// Waits for the key, then puts the list up, asks, and comes back: 1 says a line, 2 opens a shop, 3 asks yes or no, 99 is
// for taking leave, and nothing asks for it.
std::vector<TalkMachine> merchant() {
  return {{1, {waits({to(1, is(asks(kTalkKey), 1))}), state({call(2)}, {to(0, is(came_back(), 0))})}},
          {called(2),
           {state({clears(), offers(1, 900), offers(2, 901), only_if(flag(50), offers(3, 902)), offers(99, 909)},
                  {to(1, chosen(1)), to(2, chosen(2)), to(3, chosen(3)), to(5, closed())}),
            state({says(4000)}, {to(0, is(asks(kSpoken), 1))}), state({opens(kBuys, 100'500, 100'549)}, {to(0, closed())}),
            state({box(31)}, {to(4, is(asks(kYesNo), 1)), to(0, is(asks(kYesNo), 2))}), state({says(4001)}, {to(0)}),
            state({back(0)})}}};
}

}  // namespace

TEST_CASE("talk choices: a person's list, what each entry leads to, and the shop behind one") {
  const TalkChoices c = choices(merchant(), {{50, true}});
  CHECK(c.needs.empty());
  CHECK(!c.unsaid);
  REQUIRE(c.lists.size() == 2);
  const List& list = c.lists[0];
  CHECK(list.question == kChosen);
  CHECK(!list.box);
  CHECK(list.first);
  CHECK(list.under.empty());
  Row buys = sure(2, 901, Leads::Calls);
  buys.opens = {{kBuys, 100'500, 100'549, true}};
  CHECK(list.rows == std::vector<Row>{sure(1, 900, Leads::Lines), buys, sure(3, 902, Leads::List), sure(99, 909, Leads::Leaves)});
  const List& asked = c.lists[1];
  CHECK(asked.question == kYesNo);
  CHECK(asked.box);
  CHECK(!asked.first);
  CHECK(asked.says == 31);
  CHECK(asked.under == std::vector<std::pair<std::uint32_t, std::int64_t>>{{0, 3}});
  CHECK(asked.rows == std::vector<Row>{{1, std::nullopt, true, {}, {}, Leads::Lines}, {2, std::nullopt, true, {}, {}, Leads::Nothing}});
}

TEST_CASE("talk choices: a row whose flag isn't so isn't told, nor what lies behind it") {
  const TalkChoices c = choices(merchant(), {{50, false}});
  CHECK(c.needs.empty());
  REQUIRE(c.lists.size() == 1);
  CHECK(answers(c.lists[0]) == "1 2 99");
}

TEST_CASE("talk choices: a flag that isn't known is asked for, and its row isn't sure") {
  const TalkChoices c = choices(merchant());
  CHECK(c.needs == Needs{50});
  REQUIRE(c.lists.size() == 2);
  CHECK(answers(c.lists[0]) == "1 2 3? 99");
  CHECK(row(c.lists[0], 3).asks.empty());
  CHECK(answers(c.lists[1]) == "1? 2?");  // the question behind it hangs on it too
}

TEST_CASE("talk choices: what is no flag marks the rows that hang on it, by the question's number") {
  const auto with = [](const Words& has) {
    return std::vector<TalkMachine>{{1, {state({offers(1, 900), only_if(has, offers(2, 901)), offers(3, 902)}, {to(1, chosen(2))}),
                                         state({opens(kBuys, 5, 9)})}}};
  };
  for (const Words& has : {asks(kHas), is(asks(kHas), 1), invented::with(kAtLeast, asks(kRank), plain(20)), no(asks(kHas))}) {
    const TalkChoices c = choices(with(has));
    CHECK(c.needs.empty());
    REQUIRE(c.lists.size() == 1);
    CHECK(answers(c.lists[0]) == "1 2? 3");
    REQUIRE(row(c.lists[0], 2).opens.size() == 1);
    CHECK(!row(c.lists[0], 2).opens[0].sure);
  }
  CHECK(row(choices(with(asks(kHas))).lists[0], 2).asks == std::vector<std::int64_t>{kHas});
  const Words two = both(is(asks(kRank), 7), asks(kHas));
  CHECK(row(choices(with(two)).lists[0], 2).asks == std::vector<std::int64_t>{kHas, kRank});
  // An asker that knows it says so, for good.
  TalkNow n = now({});
  n.answers = {{kHas, 1}};
  CHECK(answers(choices(with(asks(kHas)), n).lists[0]) == "1 2 3");
  n.answers = {{kHas, 0}};
  CHECK(answers(choices(with(asks(kHas)), n).lists[0]) == "1 3");
  // Two of it, and one holds without it.
  CHECK(answers(choices(with(either(flag(50), asks(kHas))), Flags{{50, true}}).lists[0]) == "1 2 3");
  CHECK(answers(choices(with(both(flag(50), asks(kHas))), Flags{{50, false}}).lists[0]) == "1 3");
  // What can't be read marks it too, and has no number.
  const TalkChoices odd = choices(with(fetched(3)));
  CHECK(answers(odd.lists[0]) == "1 2? 3");
  CHECK(row(odd.lists[0], 2).asks.empty());
}

TEST_CASE("talk choices: what is asked on the way and makes no difference leaves a row sure") {
  // Another line for somebody who has the thing, and the list after both.
  for (const auto& [has, hasnt] : std::vector<std::pair<Words, Words>>{
           {asks(kHas), plain(1)}, {is(asks(kHas), 1), is(asks(kHas), 0)}, {asks(kHas), no(asks(kHas))},
           {invented::with(kAbove, asks(kRank), plain(3)), invented::with(kBelow, asks(kRank), plain(4))},
           {invented::with(kAtLeast, asks(kRank), plain(1)), is(asks(kRank), 0)}}) {
    const TalkChoices c = choices({{1, {waits({to(1, has), to(2, hasnt)}), state({says(4000)}, {to(3)}), state({says(4001)}, {to(3)}),
                                       state({offers(1, 900)}, {to(4, chosen(1))}), state({})}}});
    REQUIRE(c.lists.size() == 1);
    CHECK(answers(c.lists[0]) == "1");
  }
  // Two different things asked are no opposites.
  const TalkChoices c = choices({{1, {waits({to(1, is(asks(kRank), 3)), to(1, is(asks(kRank), 4))}), state({offers(1, 900)}, {to(2, chosen(1))}),
                                     state({})}}});
  CHECK(answers(c.lists[0]) == "1?");
  CHECK(row(c.lists[0], 1).asks == std::vector<std::int64_t>{kRank});
}

TEST_CASE("talk choices: a list built up over several states, by flags") {
  const std::vector<TalkMachine> talk = {
      {1, {state({clears()}, {to(1, flag(10)), to(2)}), state({offers(1, 900)}, {to(2)}), waits({to(3, flag(11)), to(4)}),
           state({offers(2, 901)}, {to(4)}), state({offers(9, 909)}, {to(5, chosen(1)), to(6, chosen(2)), to(7, closed())}),
           state({says(1)}), state({says(2)}), state({})}}};
  const auto shown = [&](bool one, bool two) {
    const TalkChoices c = choices(talk, {{10, one}, {11, two}});
    REQUIRE(c.lists.size() == 1);
    return answers(c.lists[0]);
  };
  CHECK(shown(true, true) == "1 2 9");
  CHECK(shown(true, false) == "1 9");
  CHECK(shown(false, true) == "2 9");
  CHECK(shown(false, false) == "9");
  const TalkChoices c = choices(talk);
  CHECK(c.needs == Needs{10, 11});
  CHECK(answers(c.lists[0]) == "1? 2? 9");
  CHECK(row(c.lists[0], 9).leads == Leads::Leaves);
}

TEST_CASE("talk choices: a list that goes up behind the state that asks about it") {
  const TalkChoices c = choices({{1, {waits({to(2, chosen(1)), to(3, closed()), to(1)}), state({clears(), offers(1, 900)}, {to(0)}),
                                     state({says(5)}, {to(0)}), state({})}}});
  REQUIRE(c.lists.size() == 1);
  CHECK(c.lists[0].rows == std::vector<Row>{sure(1, 900, Leads::Lines)});
}

TEST_CASE("talk choices: a list within a list, and one that comes up either way") {
  // 1 leads to a further list; 2 and closing it to a last one, which 1's list leads to as well.
  const TalkChoices c = choices(
      {{1, {state({clears(), offers(1, 900), offers(2, 901)}, {to(1, chosen(1)), to(2, chosen(2)), to(2, closed())}),
            state({clears(), offers(1, 910), offers(2, 911)}, {to(2, chosen(1)), to(3, closed())}),
            state({clears(), offers(5, 920)}, {to(3, chosen(5)), to(3, closed())}), state({})}}});
  REQUIRE(c.lists.size() == 3);
  CHECK(c.lists[0].first);
  CHECK(row(c.lists[0], 1).leads == Leads::List);
  CHECK(!c.lists[1].first);
  CHECK(c.lists[1].under == std::vector<std::pair<std::uint32_t, std::int64_t>>{{0, 1}});
  CHECK(row(c.lists[1], 1).leads == Leads::List);
  CHECK(row(c.lists[1], 2).leads == Leads::Leaves);
  CHECK(answers(c.lists[2]) == "5");
  CHECK(c.lists[2].first);
  CHECK(c.lists[2].under == std::vector<std::pair<std::uint32_t, std::int64_t>>{{0, 2}, {1, 1}});
}

TEST_CASE("talk choices: an answer that goes back to the beginning, and what is said there") {
  // The first state says something each time, then puts the list up; 1 goes round, 2 round by way of a gift.
  const auto talk = [](std::vector<TalkCall> begins) {
    return std::vector<TalkMachine>{
        {1, {state(std::move(begins), {to(0, chosen(1)), to(1, chosen(2)), to(2, closed())}), state({does(kGives)}, {to(0)}), state({})}}};
  };
  TalkChoices c = choices(talk({clears(), offers(1, 900), offers(2, 901)}));
  REQUIRE(c.lists.size() == 1);
  CHECK(row(c.lists[0], 1).leads == Leads::Nothing);
  CHECK(row(c.lists[0], 2).leads == Leads::Calls);
  c = choices(talk({says(5), clears(), offers(1, 900), offers(2, 901)}));
  CHECK(row(c.lists.at(0), 1).leads == Leads::Lines);
  c = choices(talk({clears(), offers(1, 900), offers(2, 901), says(5)}));
  CHECK(row(c.lists.at(0), 1).leads == Leads::Lines);
}

TEST_CASE("talk choices: a machine that asks, by what it comes back with") {
  // It is handed the text, puts the box up, and comes back with 1 for yes. Asked twice, with a list between.
  const TalkMachine asks_one{called(2),
                             {state({{1, kBox, {plain(7), handed(0), plain(3)}}}, {ends(is(asks(kYesNo), 1), {back(1)}), ends(is(asks(kYesNo), 2), {back(0)})})}};
  const TalkChoices c = choices(
      {{1, {state({call(2, {plain(31)})}, {to(1, is(came_back(), 1)), to(3, is(came_back(), 0))}), state({offers(4, 900)}, {to(2, chosen(4))}),
            state({call(2, {plain(32)})}, {to(3, is(came_back(), 1))}), state({says(5)})}}, asks_one});
  REQUIRE(c.lists.size() == 3);
  CHECK(c.lists[0].says == 31);
  CHECK(c.lists[0].first);
  CHECK(row(c.lists[0], 1).leads == Leads::List);
  CHECK(row(c.lists[0], 2).leads == Leads::Lines);
  CHECK(!c.lists[1].box);
  CHECK(c.lists[1].under == std::vector<std::pair<std::uint32_t, std::int64_t>>{{0, 1}});
  CHECK(c.lists[2].says == 32);
  CHECK(c.lists[2].under == std::vector<std::pair<std::uint32_t, std::int64_t>>{{1, 4}});
  CHECK(row(c.lists[2], 1).leads == Leads::Lines);
  CHECK(row(c.lists[2], 2).leads == Leads::Unknown);  // it comes back to where nothing waits for it
}

TEST_CASE("talk choices: a machine that puts the list up and stays out while its caller asks") {
  const TalkChoices c = choices({{1, {state({call(2)}, {to(1, chosen(1)), to(2, closed())}), state({says(5)}), state({})}},
                                 {called(2), {state({offers(1, 900), offers(2, 901)}, {to(0, plain(0))})}}});
  REQUIRE(c.lists.size() == 1);
  CHECK(answers(c.lists[0]) == "1 2");
  CHECK(row(c.lists[0], 1).leads == Leads::Lines);
  CHECK(row(c.lists[0], 2).leads == Leads::Leaves);
}

TEST_CASE("talk choices: machines that have no part in it are gone through once, for what they come back with") {
  // It says a line, and comes back with whether the player has the thing. The number of the line 0 says nothing.
  const TalkMachine tells{called(2), {state({{1, kSays, {handed(0), plain(-1)}}}, {ends(asks(kHas), {back(1)}), ends(plain(1), {back(0)})})}};
  const auto talk = [&](std::int64_t line, bool twice) {
    std::vector<TalkMachine> all = {
        {1, {state({call(2, {plain(0)})}, {to(1, no(still_out()))}),
             state({offers(1, 900), offers(2, 901)}, {to(2, chosen(1)), to(4, chosen(2))}),
             state({call(2, {plain(line)})}, {to(3, is(came_back(), 1)), to(3, is(came_back(), twice ? 0 : 2))}),
             state({offers(7, 910)}, {to(4, chosen(7))}), state({does(kCommon), does(kGives)})}}, tells};
    return choices(all);
  };
  const TalkChoices c = talk(4000, true);
  REQUIRE(c.lists.size() == 2);
  CHECK(answers(c.lists[0]) == "1 2");
  CHECK(row(c.lists[0], 1).leads == Leads::Lines);
  CHECK(row(c.lists[0], 2).leads == Leads::Calls);
  CHECK(answers(c.lists[1]) == "7");
  const TalkChoices quiet = talk(0, false);
  CHECK(row(quiet.lists[0], 1).leads == Leads::List);
  CHECK(answers(quiet.lists[1]) == "7?");
  CHECK(row(quiet.lists[1], 7).asks == std::vector<std::int64_t>{kHas});
}

TEST_CASE("talk choices: rows that are taken down before anybody is asked aren't there") {
  // Put up and taken down, and nothing comes up; and the same with another list after it.
  CHECK(choices({{1, {state({offers(1, 900), clears()}, {to(1, chosen(1)), to(1, closed())}), state({})}}}).lists.empty());
  const TalkChoices c = choices({{1, {state({clears(), offers(1, 900)}, {to(1)}), state({clears(), offers(2, 901)}, {to(2, chosen(2))}), state({})}}});
  REQUIRE(c.lists.size() == 1);
  CHECK(answers(c.lists[0]) == "2");
}

TEST_CASE("talk choices: what was chosen stays chosen until the next list") {
  // Asked again two states on: only the first answer has a line there.
  const TalkChoices c = choices({{1, {state({offers(1, 900), offers(2, 901)}, {to(1, chosen(1)), to(1, chosen(2))}), state({}, {to(2)}),
                                     state({}, {to(3, chosen(1)), to(4, chosen(2))}), state({says(5)}), state({does(kCommon)})}}});
  REQUIRE(c.lists.size() == 1);
  CHECK(row(c.lists[0], 1).leads == Leads::Lines);
  CHECK(row(c.lists[0], 2).leads == Leads::Nothing);  // what every script does counts for nothing
}

TEST_CASE("talk choices: two answers that go back to the beginning together, and part there") {
  const TalkChoices c = choices({{1, {state({}, {to(3, chosen(1)), to(4, chosen(2)), to(1)}), state({offers(1, 900), offers(2, 901)}, {to(2, chosen(1)), to(2, chosen(2))}),
                                     state({}, {to(0)}), state({says(5)}), state({})}}});
  REQUIRE(c.lists.size() == 1);
  CHECK(row(c.lists[0], 1).leads == Leads::Lines);
  CHECK(row(c.lists[0], 2).leads == Leads::Nothing);
}

TEST_CASE("talk choices: what isn't known may be otherwise a state later") {
  const TalkChoices c = choices({{1, {waits({to(1, asks(kHas))}), state({only_if(no(asks(kHas)), offers(1, 900)), offers(2, 901)}, {to(2, chosen(1))}), state({})}}});
  CHECK(answers(c.lists.at(0)) == "1? 2?");
}

TEST_CASE("talk choices: what was needed on the way counts still when it is asked again") {
  // Whoever hasn't got it never comes here, so what is there with and without it isn't sure.
  const auto has = [] { return asks(kHas); };
  const TalkChoices c = choices({{1, {waits({to(1, has())}),
                                     state({only_if(no(has()), offers(1, 900)), only_if(has(), offers(1, 900))}, {to(2, chosen(1))}), state({})}}});
  CHECK(answers(c.lists.at(0)) == "1?");
  CHECK(row(c.lists[0], 1).asks == std::vector<std::int64_t>{kHas});
}

TEST_CASE("talk choices: a state that only a way back comes to") {
  const Words near = is(asks(kNear), 1);
  const std::vector<TalkMachine> talk = {{1, {waits({to(1, flag(5)), to(2)}), state({offers(1, 900)}, {to(3, chosen(1)), to(2, near)}), waits({to(1, near)}), state({})}}};
  CHECK(answers(choices(talk, {{5, false}}).lists.at(0)) == "1");
  CHECK(answers(choices(talk, {{5, true}}).lists.at(0)) == "1");
}

TEST_CASE("talk choices: what was chosen on one of two ways isn't so on both") {
  // A question that not everybody is asked, and one may come behind it without; there it is asked what was answered.
  const auto yes = [] { return is(asks(kYesNo), 1); };
  const Words near = is(asks(kNear), 1);
  const TalkState last = state({clears(), offers(1, 900)}, {to(5, chosen(1))});
  const auto then = [](const TalkChoices& c) {
    const auto at = std::find_if(c.lists.begin(), c.lists.end(), [](const List& l) { return !l.box; });
    REQUIRE(at != c.lists.end());
    return answers(*at);
  };
  CHECK(then(choices({{1, {waits({to(1, asks(kHas)), to(3, near)}), state({box(31)}, {to(3, yes())}), state({}), waits({to(4, yes())}), last, state({})}}})) == "1?");
  // And with another question up there, which not everybody is asked either.
  CHECK(then(choices({{1, {waits({to(1, asks(kHas)), to(2, asks(kRank)), to(3, near)}), state({box(31)}, {to(3, yes())}), state({box(32)}, {to(3)}), waits({to(4, yes())}), last, state({})}}})) == "1?");
}

TEST_CASE("talk choices: a row that goes up as a state does its last calls") {
  TalkState s = waits({to(1, chosen(1)), to(1, closed())});
  s.lasts = {offers(1, 900)};
  CHECK(answers(choices({{1, {s, state({})}}}).lists.at(0)) == "1");
}

TEST_CASE("talk choices: an answer that only leaves is no way to what comes after") {
  const TalkChoices c = choices({{1, {state({clears(), offers(1, 900), offers(99, 909)}, {to(1, chosen(1)), to(2, closed())}), state({says(5)}),
                                     state({clears(), offers(4, 910)}, {to(3, chosen(4))}), state({})}}});
  REQUIRE(c.lists.size() == 2);
  CHECK(row(c.lists[0], 99).leads == Leads::Leaves);
  CHECK(c.lists[1].first);
  CHECK(c.lists[1].under.empty());
}

TEST_CASE("talk choices: a row put up twice is sure when one of them is") {
  const TalkChoices c = choices({{1, {state({only_if(asks(kHas), offers(1, 900)), only_if(flag(50), offers(1, 900)), only_if(asks(kHas), offers(1, 901))},
                                            {to(1, chosen(1))}), state({})}}}, {{50, true}});
  REQUIRE(c.lists.size() == 1);
  CHECK(c.lists[0].rows.size() == 2);
  CHECK(c.lists[0].rows[0] == Row{1, 900, true, {}, {}, Leads::Nothing});
  CHECK(c.lists[0].rows[1] == Row{1, 901, false, {kHas}, {}, Leads::Nothing});
}

TEST_CASE("talk choices: what an answer may come to, where that hangs on something") {
  // A line for whoever has the thing, said by a machine of its own or not, or that machine called for them alone.
  const TalkMachine perhaps{called(2), {state({only_if(asks(kHas), says(5)), back(0)})}}, always{called(2), {state({says(5), back(0)})}};
  const auto leads = [&](TalkCall c, const TalkMachine& other, bool list) {
    const TalkState then = list ? state({offers(2, 901)}, {to(3, chosen(2))}) : state({}, {to(3)});
    const TalkChoices all = choices({{1, {state({offers(1, 900)}, {to(1, chosen(1))}), state({std::move(c)}, {to(2)}), then, state({})}}, other});
    return row(all.lists.at(0), 1).leads;
  };
  CHECK(leads(only_if(asks(kHas), says(5)), always, false) == Leads::Lines);
  CHECK(leads(call(2), perhaps, false) == Leads::Lines);
  CHECK(leads(call(2), always, false) == Leads::Lines);
  // A list that comes in any case is what it leads to, with that line before it or not.
  CHECK(leads(only_if(asks(kHas), says(5)), always, true) == Leads::List);
  CHECK(leads(call(2), perhaps, true) == Leads::List);
  CHECK(leads(call(2), always, true) == Leads::Lines);
  // The same by two ways: the called machine says its line on one of them.
  const TalkChoices c = choices({{1, {state({offers(1, 900)}, {to(1, both(chosen(1), asks(kHas))), to(2, chosen(1))}), state({call(2)}, {to(2)}),
                                     state({offers(2, 901)}, {to(3, chosen(2))}), state({})}}, always});
  CHECK(row(c.lists.at(0), 1).leads == Leads::List);
}

TEST_CASE("talk choices: flags of the script's own don't count before they stand") {
  const std::vector<TalkMachine> talk = {{1, {state({set(60)}, {to(1, flag(60)), to(2)}), state({offers(1, 900)}, {to(2, chosen(1))}), state({})}}};
  CHECK(choices(talk, {{60, false}}).lists.empty());
  CHECK(answers(choices(talk, {{60, true}}).lists.at(0)) == "1");
}

TEST_CASE("talk choices: an answer or a shop whose number can't be read is owned up to") {
  const auto with = [](TalkCall c) {
    return std::vector<TalkMachine>{{1, {state({offers(1, 900), std::move(c)}, {to(1, chosen(1))}), state({})}}};
  };
  TalkChoices c = choices(with({1, kOffers, {handed(4), plain(901)}}));
  CHECK(c.unsaid);
  CHECK(answers(c.lists.at(0)) == "1");
  c = choices(with({1, kOffers, {plain(2), handed(4)}}));
  CHECK(!c.unsaid);
  CHECK(row(c.lists.at(0), 2).sure);
  CHECK(!row(c.lists.at(0), 2).text);
  CHECK(choices(with({1, kBuys, {plain(1)}})).unsaid);
}

TEST_CASE("talk choices: a talk without a list, and one that is nothing") {
  CHECK(choices({{1, {state({says(1)}, {to(0)})}}}).lists.empty());
  CHECK(choices({{1, {}}}).lists.empty());
}

TEST_CASE("talk choices: values kept for later words come along where every way agrees") {
  // Kept in one state, and asked in the next but one.
  const auto talk = [](std::int64_t other) {
    return std::vector<TalkMachine>{{1, {waits({to(1, both(is(kept(2, plain(5)), 5), is(asks(kNear), 1))), to(1, is(kept(2, plain(other)), other))}),
                                         state({only_if(is(fetched(2), 5), offers(1, 900)), offers(2, 901)}, {to(2, chosen(1))}), state({})}}};
  };
  CHECK(answers(choices(talk(5)).lists.at(0)) == "1 2");
  CHECK(answers(choices(talk(6)).lists.at(0)) == "1? 2");
}

TEST_CASE("talk choices: limits are met without harm, and told") {
  TalkChoiceLimits limits;
  limits.max_work = 40;
  CHECK(choices(merchant(), now({}), limits).cut_short);
  limits = {}, limits.max_rows = 2;
  TalkChoices c = choices(merchant(), now({}), limits);
  CHECK(c.cut_short);
  CHECK(answers(c.lists.at(0)) == "1 2");
  limits = {}, limits.max_lists = 1;
  c = choices(merchant(), now({{50, true}}), limits);
  CHECK(c.cut_short);
  CHECK(c.lists.size() == 1);
  // A machine that calls itself.
  CHECK(choices({{1, {state({offers(1, 900)}, {to(1)}), state({call(1)}, {to(2, chosen(1))}), state({})}}}, now({})).cut_short);
}

TEST_CASE("talk choices: made-up talks of any shape come to an end") {
  std::mt19937 dice(20'261'227);
  const auto roll = [&](int n) { return static_cast<int>(dice() % static_cast<unsigned>(n)); };
  std::size_t in_parts = 0, rows = 0, met = 0, again = 0, turns = 0, as_part = 0;
  for (int round = 0; round < 12'000; ++round) {
    std::vector<TalkMachine> talk;
    const bool parts = round >= 8'000;  // some of its machines are parts, begun and over wherever it falls
    const int machines = 1 + roll(5);
    const int states = 1 + roll(6);
    const auto words = [&]() -> Words {
      const int n = roll(5);
      if (parts && roll(4) == 0) return is(asks(kLast), 1000 + n);
      switch (roll(10)) {
        case 0: return plain(1);
        case 1: return flag(1 + n);
        case 2: return no(flag(1 + n));
        case 3: return chosen(n);
        case 4: return is(asks(kYesNo), n);
        case 5: return is(came_back(), n);
        case 6: return both(asks(kHas), flag(1 + n));
        case 7: return either(is(asks(kRank), n), no(still_out()));
        default: return is(asks(kNear), 1);
      }
    };
    const auto one = [&]() -> TalkCall {
      const int n = roll(3), other = roll(5), machine = roll(machines);  // one after the other, the same everywhere
      if (parts && roll(5) == 0) return does(n == 0 ? kOver : kBegins, {plain(1000 + other)});
      switch (roll(9)) {
        case 0:
        case 1: return offers(1 + n, 900 + other);
        case 2: return clears();
        case 3: return box(30 + n);
        case 4: return opens(kBuys, n, 10 + other);
        // Not by what was chosen: a row that only an earlier choice puts on the same list isn't looked for (talk_choices.hpp).
        case 5: return only_if(other < 3 ? flag(1 + other) : other == 3 ? asks(kHas) : is(asks(kNear), 1), offers(1 + n, 910));
        case 6: return back(n);
        case 7: return says(n);
        default: return call(1 + machine, {plain(other % 2)});
      }
    };
    for (int m = 0; m < machines; ++m) {
      TalkMachine machine{m == 0 ? 1 : parts && m % 2 == 1 ? 1000 + m : called(m + 1), {}};
      for (int s = 0; s < states; ++s) {
        TalkState its;
        for (int i = roll(3); i > 0; --i) its.begins.push_back(one());
        if (roll(5) == 0) its.ends.push_back(one());
        if (roll(5) == 0) its.lasts.push_back(one());
        for (int i = roll(4); i > 0; --i) {
          const int next = roll(states + 1) - 1, within = roll(states);
          TalkBranch b = to(next, words());
          if (roll(4) == 0) b.calls.push_back(one());
          if (roll(5) == 0) b.within.push_back(to(within, words()));
          its.branches.push_back(std::move(b));
        }
        machine.states.push_back(std::move(its));
      }
      talk.push_back(std::move(machine));
    }
    CAPTURE(round);
    const auto now = [&](const Flags& f) { return with_parts(::now(f)); };
    const TalkChoices c = choices(talk, now({{1, true}, {2, false}}), {});
    // As a part that a machine before it begins, in the state that waits for it or on the way there, it offers the same.
    if (round < 2'000) {
      std::vector<TalkMachine> parted = talk;
      const Bytes alone = invented::talk(talk);
      const Talk its = *Talk::open(alone);
      const auto first = first_machine(its, TalkMachines(its));
      REQUIRE(first);
      const std::int64_t part = its.machines()[*first].number;
      const TalkCall begins = does(kBegins, {plain(part)});
      const TalkState wait = waits({to(2, is(asks(kLast), part))});
      TalkBranch goes = to(1);
      goes.calls = {begins};
      const bool by_the_way = round % 2 == 0;
      parted.insert(parted.begin(), {5'000, {by_the_way ? waits({goes}) : state({begins}, {to(2, is(asks(kLast), part))}), wait, state({})}});
      const TalkChoices there = choices(parted, now({{1, true}, {2, false}}), {});
      if (!there.cut_short && !c.cut_short) {
        ++as_part;
        CHECK(there.lists == c.lists);
        CHECK(there.needs == c.needs);
      }
    }
    // Where one way through the script comes to a choice, its answers are among those told, and sure.
    const Flags flags = {{1, true}, {2, false}, {3, true}, {4, false}, {5, true}};
    TalkNow one_way = now(flags);
    one_way.answers = {{kHas, 1}, {kRank, 2}};
    const TalkChoices all_known = choices(talk, one_way, {});
    one_way.answers.push_back({kNear, 1});
    // However the flags that aren't known turn out: what was sure still is, and nothing is there that wasn't told of.
    if (round < 2'000) {
      TalkChoiceLimits all;
      all.unseen = true;
      const TalkChoices open = choices(talk, now({{1, true}, {2, false}}), all);
      for (int turned = 0; turned < 8 && !open.cut_short; ++turned) {
        const auto is_set = [&](int bit) { return (turned >> bit & 1) != 0; };
        const Flags so = {{1, true}, {2, false}, {3, is_set(0)}, {4, is_set(1)}, {5, is_set(2)}};
        const TalkChoices then = choices(talk, now(so), all);
        if (then.cut_short) continue;
        ++turns;
        CAPTURE(turned);
        CHECK(only_these(open, then, true));
        CHECK(only_these(then, open, false));
        // And asked again with what it needs, until that is nothing new, it is the list with every flag known.
        Flags told = {{1, true}, {2, false}};
        TalkChoices at = c;
        for (bool more = true; more && !at.cut_short;) {
          more = false;
          for (const std::uint32_t flag : at.needs) {
            if (const auto its = so.find(flag); its != so.end()) more = told.insert(*its).second || more;
          }
          if (more) at = choices(talk, now(told), {});
        }
        const TalkChoices known = choices(talk, now(so), {});
        if (at.cut_short || known.cut_short) continue;
        CHECK((only_these(at, known, true) && only_these(known, at, true)));
        CHECK((only_these(at, known, false) && only_these(known, at, false)));
      }
    }
    const Bytes file = invented::talk(talk);
    const Talk script = *Talk::open(file);
    const NextLines run = next_lines(script, one_way);
    if (run.why == TalkHalt::Choice) {
      ++met, in_parts += parts;
      const auto told = [&](const NextLines& at, bool first) {
        for (const TalkOffer& o : at.offered) {
          CAPTURE(o.answer);
          CHECK(std::any_of(all_known.lists.begin(), all_known.lists.end(), [&](const List& l) {
            return (l.first || !first) && std::any_of(l.rows.begin(), l.rows.end(), [&](const Row& r) {
              return r.answer == o.answer && r.text == o.text && r.sure;
            });
          }));
        }
      };
      told(run, true);
      // And with each of them given, those of the next choice, and that somebody speaks before it.
      for (const TalkOffer& o : run.offered) {
        one_way.chosen = {o.answer};
        const NextLines then = next_lines(script, one_way);
        if (then.why == TalkHalt::Choice) ++again, told(then, false);
        if (then.choices != 1 || then.lines.size() == then.since || then.lines[then.since].number == 0) continue;
        CHECK(std::any_of(all_known.lists.begin(), all_known.lists.end(), [&](const List& l) {
          return std::any_of(l.rows.begin(), l.rows.end(), [&](const Row& r) { return r.answer == o.answer && r.leads != Leads::Nothing; });
        }));
      }
    }
    for (std::size_t l = 0; l < c.lists.size(); ++l) {
      const List& list = c.lists[l];
      CHECK(!list.rows.empty());
      CHECK((list.first || !list.under.empty()));
      CHECK(std::is_sorted(list.under.begin(), list.under.end()));
      rows += list.rows.size();
      for (const auto& [other, answer] : list.under) {
        REQUIRE(other < c.lists.size());
        static_cast<void>(row(c.lists[other], answer));
      }
      for (const Row& r : list.rows) CHECK((!r.sure || r.asks.empty()));
    }
    CHECK(!c.needs.contains(1));
    CHECK(!c.needs.contains(2));
  }
  CHECK(rows > 3'000);
  CHECK(as_part > 1'000);
  CHECK(met > 200);
  CHECK(in_parts > 50);
  CHECK(again > 50);
  CHECK(turns > 10'000);
}

TEST_CASE("choices in a talk: a list that lies in a part, which no call leads to, is found as one that is called") {
  for (const bool fifty : {false, true}) {
    CAPTURE(fifty);
    const TalkChoices plainly = choices(merchant(), Flags{{50, fifty}});
    REQUIRE(plainly.lists.size() == (fifty ? 2 : 1));
    CHECK(choices(in_a_part(merchant(), false), Flags{{50, fifty}}).lists.empty());  // without the leads nothing comes to it
    for (const bool by_the_way : {false, true}) {
      CAPTURE(by_the_way);
      const TalkChoices found = choices(in_a_part(merchant(), by_the_way), with_parts(now({{50, fifty}})));
      CHECK(!found.cut_short);
      REQUIRE(found.lists.size() == plainly.lists.size());
      for (std::size_t l = 0; l < found.lists.size(); ++l) CHECK(found.lists[l].rows == plainly.lists[l].rows);
      CHECK(found.needs == plainly.needs);
    }
  }
}

TEST_CASE("choices in a talk: a list in a part that is begun again and again while it is out") {
  // The machine goes round beside the part, and begins it at every turn until it is told that the part is over.
  std::vector<TalkMachine> all = in_a_part(merchant(), false);
  const TalkCall begins = does(kBegins, {plain(1000)});
  all[0].states[1] = state({begins}, {to(0, is(asks(kLast), 1000)), to(2)});
  all[0].states.push_back(state({begins}, {to(1)}));
  for (const bool fifty : {false, true}) {
    CAPTURE(fifty);
    TalkNow n = with_parts(now({{50, fifty}}));
    const TalkChoices plainly = choices(merchant(), Flags{{50, fifty}}), found = choices(all, n);
    CHECK(!found.cut_short);
    REQUIRE(found.lists.size() == plainly.lists.size());
    for (std::size_t l = 0; l < found.lists.size(); ++l) CHECK(found.lists[l].rows == plainly.lists[l].rows);
    CHECK(found.needs == plainly.needs);
    // Run as the game would, it comes to the same list, and behind an answer to its line.
    const Bytes file = invented::talk(all);
    const Talk script = *Talk::open(file);
    n.answers = {{kTalkKey, 1}};
    const NextLines run = next_lines(script, n);
    REQUIRE(run.why == TalkHalt::Choice);
    REQUIRE(run.offered.size() == found.lists[0].rows.size());
    for (std::size_t r = 0; r < run.offered.size(); ++r) {
      CHECK(run.offered[r].answer == found.lists[0].rows[r].answer);
      CHECK(run.offered[r].text == found.lists[0].rows[r].text);
    }
    n.chosen = {1};
    const NextLines behind = next_lines(script, n);
    REQUIRE(behind.lines.size() == 1);
    CHECK(behind.lines[0].number == 4000);
  }
}

TEST_CASE("choices in a talk: a part that is begun only with a flag, or that isn't there") {
  std::vector<TalkMachine> all = in_a_part(merchant(), false);
  Words& there = all[0].states[0].branches[0].words;
  there = both(there, flag(60));
  const TalkChoices open = choices(all, with_parts(now({{50, true}, {60, true}})));
  REQUIRE(!open.lists.empty());
  CHECK(row(open.lists[0], 1).sure);
  CHECK(choices(all, with_parts(now({{50, true}, {60, false}}))).lists.empty());
  const TalkChoices unknown = choices(all, with_parts(now({{50, true}})));
  REQUIRE(!unknown.lists.empty());
  CHECK(!row(unknown.lists[0], 1).sure);
  CHECK(row(unknown.lists[0], 1).asks.empty());
  CHECK(unknown.needs.contains(60));
  all.back().number = 1001;
  CHECK(choices(all, with_parts(now({{50, true}, {60, true}}))).lists.empty());
}

TEST_CASE("choices in a talk: a list has the same mark whatever the flags are, and another list another one") {
  const auto marks = [](const std::vector<TalkMachine>& machines, Flags flags) {
    std::map<std::pair<std::int64_t, std::int64_t>, std::set<std::uint32_t>> out;  // by the question and the first answer
    for (const List& l : choices(machines, std::move(flags)).lists) out[{l.question, l.rows.back().answer}].insert(l.mark);
    return out;
  };
  const auto with = marks(merchant(), {{50, true}}), without = marks(merchant(), {{50, false}});
  REQUIRE(with.size() == 2);
  const auto list = with.at({kChosen, 99}), box = with.at({kYesNo, 2});
  CHECK(list.size() == 1);
  CHECK(box.size() == 1);
  CHECK(list != box);
  CHECK(without.at({kChosen, 99}) == list);
  CHECK(marks(merchant(), {}).at({kYesNo, 2}) == box);
  // Its first row hangs on a flag, and nothing clears it before.
  const std::vector<TalkMachine> bare{{1, {state({only_if(flag(4), offers(1, 900)), offers(2, 901)}, {to(1, chosen(2))}), state({})}}};
  CHECK(marks(bare, {{4, true}}) == marks(bare, {{4, false}}));
  // The same list twice, behind an answer of its own and without one, and a machine that is handed another number.
  const std::vector<TalkMachine> twice{{1, {state({call(2, {plain(5)})}, {to(1, is(came_back(), 0))}),
                                            state({call(2, {plain(6)})}, {to(2, is(came_back(), 0))}), state({})}},
                                       {called(2), {state({clears(), offers(1, 900), offers(3, 901)}, {to(1, chosen(1))}), state({back(0)})}}};
  const TalkChoices c = choices(twice, Flags{});
  std::set<std::uint32_t> apart;
  for (const List& l : c.lists) apart.insert(l.mark);
  CHECK(apart.size() == 2);
  // A number handed that hangs on a flag, and one that hangs on what nobody told: neither changes the mark.
  const auto handed = [](const Words& number) {
    return std::vector<TalkMachine>{{1, {state({call(2, {plain(5), number})}, {to(1, is(came_back(), 0))}), state({})}},
                                    {called(2), {state({clears(), offers(1, 900), offers(3, 901)}, {to(1, chosen(1))}), state({back(0)})}}};
  };
  std::set<std::uint32_t> one;
  std::size_t lists = 0;
  for (const Flags& flags : {Flags{{4, true}}, Flags{{4, false}}, Flags{}}) {
    for (const auto& machines : {handed(flag(4)), handed(asks(77))}) {
      for (const List& l : choices(machines, flags).lists) one.insert(l.mark), ++lists;
    }
  }
  CHECK(lists == 6);
  CHECK(one.size() == 1);
}
