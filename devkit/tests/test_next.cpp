#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "en/dk/talk.hpp"
#include "invented_talk.hpp"
#include "next.hpp"

// The reader's answer about a talk's next lines, on talks made up here. The calls and questions are those of
// en/dk/talk_leads.hpp.
using namespace en::dk;
using invented::Bytes;
using invented::flag;
using invented::is;
using invented::plain;
using invented::TalkBranch;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;
using invented::Words;
using Found = messages::LinesFound;
using Why = Found::Why;
using Stay = Found::Stay;
using Lines = std::vector<std::uint32_t>;

namespace {

TalkCall says(std::int64_t row) { return {1, 1, {plain(row), plain(-1), plain(-1), plain(0)}}; }
TalkCall offers(std::int64_t answer, std::int64_t text) { return {1, 19, {plain(answer), plain(text), plain(-1)}}; }
TalkBranch to(int state, Words words = plain(1)) { return {std::move(words), state}; }
TalkBranch when(std::int64_t question, std::int64_t with, int state) { return to(state, is(invented::ask(question), with)); }

// Waits for the talk's key, then goes on with `states`, of which the first is the second.
Found answer(std::vector<TalkState> states, messages::Lines q) {
  states.insert(states.begin(), TalkState{{when(56, 1, 1)}});
  const Bytes file = invented::talk({TalkMachine{1, std::move(states)}});
  const auto talk = Talk::open(file);
  REQUIRE(talk);
  q.id = 9;
  const Found out = child::lines_of(*talk, 301, q);
  CHECK(out.id == 9);
  CHECK(out.of == Found::Of::Talk);
  CHECK(out.talk == 301);
  // Whatever it is, the messages' own rules hold for it.
  const std::string bytes = messages::bytes_of(messages::Answer(out));
  std::array<char, messages::kLengthsBytes> begin{};
  std::copy_n(bytes.begin(), begin.size(), begin.begin());
  const auto lengths = messages::answer_lengths(begin);
  REQUIRE(lengths);
  const auto back = messages::read_answer(std::string_view(bytes).substr(begin.size(), lengths->head), {});
  REQUIRE(back);
  CHECK(*back == messages::Answer(out));
  return out;
}

}  // namespace

TEST_CASE("next: the lines up to the end, with the flags as they are told") {
  const std::vector<TalkState> states{{{to(2)}, {says(5'000)}},
                                      {{to(3, flag(700)), to(4)}},
                                      {{}, {says(5'100)}},
                                      {{}, {says(5'200), says(-1), says(5'210)}}};
  Found a = answer(states, {});
  CHECK(a.lines == Lines{5'000});
  CHECK(a.why == Why::Flag);
  CHECK(a.asks == 700);
  CHECK(a.needs == Lines{700});
  messages::Lines q;
  q.on = {700};
  a = answer(states, q);
  CHECK(a.lines == Lines{5'000, 5'100});
  CHECK(a.why == Why::Over);
  CHECK(!a.asks);
  CHECK(a.needs.empty());
  q.on = {3}, q.off = {700, 701};
  a = answer(states, q);
  CHECK(a.lines == Lines{5'000, 5'200, 5'210});  // -1 is no line
  CHECK(!a.more);
}

TEST_CASE("next: a choice, and what is said behind each answer") {
  const std::vector<TalkState> states{
      {{to(2)}, {says(5'000)}},
      {{when(23, 1, 3), when(23, 2, 4)}, {{1, 20}, offers(1, 900), offers(2, 777)}},
      {{to(5, flag(702))}, {says(5'100)}},
      {{}, {says(5'200)}},
      {{}, {says(5'300)}}};
  Found a = answer(states, {});
  CHECK(a.lines == Lines{5'000});
  CHECK(a.why == Why::Choice);
  REQUIRE(a.behind.size() == 2);
  CHECK(a.behind[0] == Found::Offer{1, 900, Why::Flag, 702, {5'100}});
  CHECK(a.behind[1] == Found::Offer{2, 777, Why::Over, {}, {5'200}});
  CHECK(a.needs == Lines{702});
  messages::Lines q;
  q.on = {702}, q.chosen = {1};
  a = answer(states, q);
  CHECK(a.lines == Lines{5'100, 5'300});  // what stands before the answer has been said
  CHECK(a.why == Why::Over);
  CHECK(a.behind.empty());
}

TEST_CASE("next: after an answer, with the flags that the talk began with, and never another talk's lines") {
  // Whoever is met for the first time is greeted, and asked something; whoever comes again hears one line.
  const std::vector<TalkState> states{
      {{to(2, flag(710)), to(3)}},
      {{}, {says(6'000)}},
      {{to(4)}, {says(5'000), {1, 11, {plain(710), plain(1)}}}},
      {{when(23, 1, 5), when(23, 2, 6)}, {{1, 20}, offers(1, 900), offers(2, 777)}},
      {{to(7)}, {says(5'100)}},
      {{}, {says(5'200)}},
      {{when(23, 1, 8), when(23, 2, 6)}, {says(5'110), {1, 20}, offers(1, 901), offers(2, 778)}},
      {{}, {says(5'300)}}};
  messages::Lines q;
  q.off = {710};
  Found a = answer(states, q);
  CHECK(a.lines == Lines{5'000});
  CHECK(a.why == Why::Choice);
  q.chosen = {1};
  a = answer(states, q);
  CHECK(a.lines == Lines{5'100, 5'110});
  CHECK(a.why == Why::Choice);
  REQUIRE(a.behind.size() == 2);
  CHECK(a.behind[0].lines == Lines{5'300});
  CHECK(a.behind[1].lines == Lines{5'200});
  q.chosen = {1, 2};
  CHECK(answer(states, q).lines == Lines{5'200});
  // The flag as the greeting left it: that is the talk of somebody who comes again, and it has no such choice.
  q.on = {710}, q.off = {};
  a = answer(states, q);
  CHECK(a.lines.empty());
  CHECK(a.why == Why::Elsewhere);
  CHECK(a.behind.empty());
  // It isn't known: that is what holds it up, and it says so.
  q.on = {};
  a = answer(states, q);
  CHECK(a.lines.empty());
  CHECK(a.why == Why::Flag);
  CHECK(a.asks == 710);
}

TEST_CASE("next: what it asks that is no flag, and what the asker knows of it") {
  const std::vector<TalkState> states{{{when(345, 7, 2)}, {says(5'000)}}, {{}, {says(5'100)}}};
  Found a = answer(states, {});
  CHECK(a.lines == Lines{5'000});
  CHECK(a.why == Why::Asks);
  CHECK(a.asks == 345);
  messages::Lines q;
  q.known = {{345, 7}};
  CHECK(answer(states, q).lines == Lines{5'000, 5'100});
  CHECK(a.stays.empty());
  q.known = {{345, 8}};
  a = answer(states, q);
  CHECK(a.lines == Lines{5'000});
  CHECK(a.why == Why::Waits);
  CHECK(a.stays == std::vector<Stay>{{false, 345, Stay::How::Same, 7, 1}});
  q.known = {{56, 0}};  // the key isn't pressed
  a = answer(states, q);
  CHECK(a.lines.empty());
}

TEST_CASE("next: what nearly every script asks before the talk is answered as for somebody idle") {
  std::vector<TalkState> states;
  const std::vector<std::int64_t> asked{0, 3, 5, 12, 19, 26, 27, 52, 58, 59, 60, 205, 228, 229};
  for (const std::int64_t question : asked) states.push_back({{when(question, 0, static_cast<int>(states.size()) + 2)}});
  states.push_back({{}, {says(5'000)}});
  CHECK(answer(states, {}).lines == Lines{5'000});
  messages::Lines q;
  q.known = {{27, 1}};  // the asker knows better
  const Found a = answer(states, q);
  CHECK(a.lines.empty());
  CHECK(a.why == Why::Waits);
}

TEST_CASE("next: what is asked where it stays, and never which flag") {
  // Two flags, a number that is told and one that is too large, in one state.
  const std::vector<TalkState> states{{{to(2, flag(700)), to(2, flag(701)), when(345, 100, 2), when(345, 101, 2), when(345, 5'000, 2)},
                                       {says(5'000)}},
                                      {}};
  messages::Lines q;
  q.off = {700, 701}, q.known = {{345, 8}};
  const Found a = answer(states, q);
  CHECK(a.why == Why::Waits);
  REQUIRE(a.stays.size() == 3);
  CHECK(a.stays[0].question == 15);
  CHECK(a.stays[0].times == 2);
  CHECK(a.stays[1] == Stay{false, 345, Stay::How::Same, std::nullopt, 2});
  CHECK(a.stays[2] == Stay{false, 345, Stay::How::Same, 100, 1});
}

TEST_CASE("next: never more than a message may hold") {
  std::vector<TalkCall> many;
  for (int i = 0; i < 40; ++i) many.push_back(says(5'000 + i));
  Found a = answer({{{}, many}}, {});
  CHECK(a.lines.size() == messages::kMostLines);
  CHECK(a.why == Why::TooLong);
  CHECK(a.more);
  many.resize(messages::kMostLines);
  a = answer({{{}, many}}, {});
  CHECK(a.lines.size() == messages::kMostLines);
  CHECK(!a.more);
  // A line that is reckoned from something not known ends what is told.
  a = answer({{{}, {says(5'000), {1, 1, {invented::ask(999), plain(-1)}}, says(5'001)}}}, {});
  CHECK(a.lines == Lines{5'000});
  CHECK(a.why == Why::Unclear);
  // Of more flags than may be told, the one that holds it up is among them.
  std::vector<TalkBranch> flags{to(2, flag(900'000))};
  for (int i = 0; i < 600; ++i) flags.push_back(to(2, flag(1'000 + i)));
  a = answer({{flags}, {}}, {});
  CHECK(a.why == Why::Flag);
  CHECK(a.asks == 900'000);
  CHECK(a.needs.size() == messages::kMostFlags);
  CHECK(a.needs.back() == 900'000);
  CHECK(a.more);
  // And more answers than may be told.
  std::vector<TalkCall> offered;
  std::vector<TalkBranch> chosen;
  for (int i = 1; i <= 20; ++i) offered.push_back(offers(i, 900 + i)), chosen.push_back(when(23, i, 2));
  a = answer({{chosen, offered}, {{}, {says(5'000)}}}, {});
  CHECK(a.why == Why::Choice);
  CHECK(a.behind.size() == messages::kMostOffers);
  CHECK(a.more);
}
