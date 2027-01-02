#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "choices.hpp"
#include "en/dk/talk_leads.hpp"
#include "en/dk/talk.hpp"
#include "en/dk/talk_leads.hpp"
#include "invented_talk.hpp"

// The answer to the question of a person's lists, with the calls and questions of the game's own scripts, in talks made up here.
using namespace en::dk;
using invented::ask;
using invented::Bytes;
using invented::flag;
using invented::is;
using invented::plain;
using invented::TalkBranch;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;
using invented::Words;
using Found = messages::ChoicesFound;
using Leads = Found::Leads;
using Numbers = std::vector<std::uint32_t>;

namespace {

TalkCall says(std::int64_t row) { return {1, 1, {plain(row), plain(-1), plain(-1), plain(0)}}; }
TalkCall offers(std::int64_t answer, std::int64_t text) { return {1, 19, {plain(answer), plain(text), plain(-1)}}; }
TalkCall offers_if(const Words& words, std::int64_t answer, std::int64_t text) {
  return {5, 19, {words, plain(answer), plain(text), plain(-1)}};
}
TalkCall buys(std::int64_t first, std::int64_t last) { return {1, 22, {plain(first), plain(last)}}; }
TalkCall clears() { return {1, 20}; }
TalkCall box(std::int64_t text) { return {1, 17, {plain(8), plain(text), plain(3), plain(4), plain(2)}}; }
TalkBranch to(int state, Words words = plain(1)) { return {std::move(words), state}; }
Words chosen(std::int64_t answer) { return is(ask(23), answer); }
constexpr int kEnd = 1;

struct Asked {
  Found found;
  std::vector<std::int32_t> texts;  // whose words were asked for
};
// Waits for the talk's key (0), has an end (1), and goes on with `states` from the third.
Asked answer(std::vector<TalkState> states, messages::Choices q = {}, std::size_t length = 5, bool in_a_part = false) {
  states.insert(states.begin(), {TalkState{{to(2, is(ask(kTalkKeyAsked), 1))}}, TalkState{}});
  std::vector<TalkMachine> machines{{1, std::move(states)}};
  if (in_a_part) {
    // They are the part 1000, and the machine that the game runs begins it at every turn while it is out.
    const TalkCall begins{1, 119, {plain(1000)}};
    machines[0].number = 1000;
    machines.insert(machines.begin(), {1, {{{to(1)}, {begins}}, {{to(0)}, {begins}}}});
  }
  const Bytes file = invented::talk(machines);
  const auto talk = Talk::open(file);
  REQUIRE(talk);
  q.id = 9;
  Asked out;
  out.found = child::choices_of(*talk, 301, q, [&](std::int32_t text) -> std::optional<std::string> {
    out.texts.push_back(text);
    if (text == 404) return std::nullopt;
    return std::string(length, static_cast<char>('a' + text % 26));
  });
  CHECK(out.found.id == 9);
  CHECK(out.found.of == messages::LinesFound::Of::Talk);
  CHECK(out.found.talk == 301);
  // Whatever it is, the messages' own rules hold for it.
  const std::string bytes = messages::bytes_of(messages::Answer(out.found));
  std::array<char, messages::kLengthsBytes> begin{};
  std::copy_n(bytes.begin(), begin.size(), begin.begin());
  const auto lengths = messages::answer_lengths(begin);
  REQUIRE(lengths);
  const auto back = messages::read_answer(std::string_view(bytes).substr(begin.size(), lengths->head),
                                          std::string_view(bytes).substr(begin.size() + lengths->head));
  REQUIRE(back);
  CHECK(*back == messages::Answer(out.found));
  return out;
}

// A merchant's: a question and its line, the wares, and a question of their own behind the third, which a flag opens.
std::vector<TalkState> merchant() {
  return {{{to(3, chosen(1)), to(4, chosen(2)), to(5, chosen(3)), to(kEnd, is(ask(kTalkKeyAsked), 0))},
           {clears(), offers(1, 26), offers(2, 27), offers_if(flag(700), 3, 28), offers(99, 404)}},
          {{to(2)}, {says(5'000)}},
          {{to(2)}, {buys(100'500, 100'549)}},
          {{to(3, is(ask(22), 1)), to(2, is(ask(22), 2))}, {box(31)}}};
}

}  // namespace

TEST_CASE("choices: a person's list with its words, what of it is sure, and the flags to look at") {
  Asked a = answer(merchant());
  CHECK(a.found.needs == Numbers{700});
  CHECK(!a.found.more);
  REQUIRE(a.found.lists.size() == 2);
  const Found::List& list = a.found.lists[0];
  CHECK(!list.box);
  CHECK(list.first);
  CHECK(!list.says);
  CHECK(list.rows == std::vector<Found::Row>{{1, 26, true, {}, {}, "aaaaa", Leads::Lines},
                                             {2, 27, true, {}, {{22, 100'500, 100'549, true}}, "bbbbb", Leads::Calls},
                                             {3, 28, false, {}, {}, "ccccc", Leads::List},
                                             {99, 404, true, {}, {}, "", Leads::Leaves}});
  // Nothing of the question is sure as long as the flag isn't known. Its words are there for when the screen tells of it.
  CHECK(a.found.lists[1].box);
  CHECK(a.found.lists[1].says == 31);
  CHECK(a.found.lists[1].words == "fffff");
  CHECK(std::ranges::none_of(a.found.lists[1].rows, &Found::Row::sure));
  CHECK(a.texts == std::vector<std::int32_t>{26, 27, 28, 404, 31});

  messages::Choices q;
  q.on = {700};
  a = answer(merchant(), q);
  CHECK(a.found.needs.empty());
  REQUIRE(a.found.lists.size() == 2);
  CHECK(a.found.lists[0].rows[2] == Found::Row{3, 28, true, {}, {}, "ccccc", Leads::List});
  const Found::List& asked = a.found.lists[1];
  CHECK(asked.words == "fffff");
  CHECK(!asked.first);
  CHECK(asked.under == std::vector<Found::Under>{{0, 3}});
  CHECK(asked.rows == std::vector<Found::Row>{{1, {}, true, {}, {}, "", Leads::Lines}, {2, {}, true, {}, {}, "", Leads::Nothing}});

  q.on = {}, q.off = {700};
  a = answer(merchant(), q);
  REQUIRE(a.found.lists.size() == 1);
  CHECK(a.found.lists[0].rows.size() == 3);
}

TEST_CASE("choices: a list in a part that is begun again and again is the list that stands alone") {
  for (const Numbers& on : {Numbers{}, Numbers{700}}) {
    messages::Choices q;
    q.on = on;
    const Asked alone = answer(merchant(), q), part = answer(merchant(), q, 5, true);
    REQUIRE(part.found.lists.size() == 2);
    CHECK(part.found.needs == alone.found.needs);
    CHECK(part.found.more == alone.found.more);
    CHECK(part.texts == alone.texts);
    for (std::size_t l = 0; l < 2; ++l) {
      CHECK(part.found.lists[l].rows == alone.found.lists[l].rows);
      CHECK(part.found.lists[l].under == alone.found.lists[l].under);
      CHECK(part.found.lists[l].words == alone.found.lists[l].words);
      CHECK(part.found.lists[l].first == alone.found.lists[l].first);
    }
  }
}

TEST_CASE("choices: what is no flag, told by its question, and what the asker knows of it") {
  // Whether something is carried, with its number; and something that changes while one stands there.
  const std::vector<TalkState> states{{{to(kEnd, chosen(1))}, {offers_if(ask(16), 1, 26), offers_if(is(ask(57), 0), 2, 27)}}};
  messages::Choices q;
  Asked a = answer(states, q);
  REQUIRE(a.found.lists.size() == 1);
  CHECK(a.found.lists[0].rows[0].asks == Numbers{16});
  CHECK(!a.found.lists[0].rows[0].sure);
  CHECK(a.found.lists[0].rows[1].sure);
  q.known = {{16, 1}, {57, 1}};
  a = answer(states, q);
  CHECK(a.found.lists.at(0).rows[0].sure);
  CHECK(a.found.lists[0].rows[1].sure);  // what it is just now says nothing
  q.known = {{16, 0}};
  CHECK(answer(states, q).found.lists.at(0).rows.size() == 1);
  // The two flags that never change.
  const std::vector<TalkState> always{{{to(kEnd, chosen(1))}, {offers_if(flag(kFlagAlwaysOn), 1, 26), offers_if(flag(kFlagAlwaysOff), 2, 27)}}};
  a = answer(always);
  CHECK(a.found.needs.empty());
  CHECK(a.found.lists.at(0).rows.size() == 1);
}

TEST_CASE("choices: a talk without any") {
  const Found a = answer({{{}, {says(5'000)}}}).found;
  CHECK(a.lists.empty());
  CHECK(!a.more);
}

TEST_CASE("choices: words that no message may hold are left out, and that is told") {
  const std::vector<TalkState> states{{{to(kEnd, chosen(1))}, {offers(1, 26)}}};
  CHECK(answer(states, {}, messages::kMostRowWords).found.lists.at(0).rows[0].words.size() == messages::kMostRowWords);
  const Asked a = answer(states, {}, messages::kMostRowWords + 1);
  CHECK(a.found.more);
  CHECK(a.found.lists.at(0).rows[0].sure);
  CHECK(a.found.lists[0].rows[0].words.empty());
}

TEST_CASE("choices: never more than a message may hold") {
  // Rows whose number or text no message holds, and more of them than it does.
  constexpr std::uint8_t kPlus = 0x8c;
  const Words large = invented::with(kPlus, plain(2'000'000'000), plain(2'000'000'000));
  Asked a = answer({{{to(kEnd, chosen(1))}, {{1, 19, {large, plain(26)}}, {1, 19, {plain(1), large}}, offers(2, 27)}}});
  CHECK(a.found.more);
  REQUIRE(a.found.lists.size() == 1);
  CHECK(a.found.lists[0].rows.size() == 2);
  CHECK(!a.found.lists[0].rows[0].text);

  std::vector<TalkCall> many;
  Words all = ask(1'000);
  for (int i = 1; i < 12; ++i) all = invented::both(all, ask(1'000 + i));
  for (int i = 0; i < 100; ++i) many.push_back(offers_if(all, i, 26));
  std::vector<TalkCall> wares;
  for (int i = 0; i < 60; ++i) wares.push_back(buys(i, i + 1));
  a = answer({{{to(3, chosen(1))}, many}, {{}, wares}});
  CHECK(a.found.more);
  REQUIRE(a.found.lists.size() == 1);
  CHECK(a.found.lists[0].rows.size() == messages::kMostRows);
  std::size_t asks = 0;
  for (const auto& r : a.found.lists[0].rows) {
    CHECK(r.asks.size() <= messages::kMostRowAsks);
    asks += r.asks.size();
  }
  CHECK(asks == messages::kMostRowsAsk);
  CHECK(a.found.lists[0].rows[1].opens.size() == messages::kMostOpens);

  // List behind list: those that would come too late are gone, and nothing points to them.
  std::vector<TalkState> chain;
  for (int i = 0; i < 30; ++i) chain.push_back({{to(3 + i, chosen(1)), to(3 + i, chosen(2))}, {clears(), offers(1, 26), offers(2, 27)}});
  chain.push_back({});
  a = answer(chain);
  CHECK(a.found.more);
  CHECK(a.found.lists.size() == messages::kMostLists);
  CHECK(a.found.lists.back().under.size() == 2);

  std::vector<TalkState> flags{{{to(kEnd, chosen(1))}, {}}};
  for (int i = 0; i < 600; ++i) flags[0].begins.push_back(offers_if(flag(1'000 + i), 1, 26));
  a = answer(flags);
  CHECK(a.found.more);
  CHECK(a.found.needs.size() == messages::kMostFlags);
}
