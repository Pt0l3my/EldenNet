#include <doctest.h>

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "en/dk/talk.hpp"
#include "en/dk/talk_named.hpp"
#include "invented_talk.hpp"

// Talks made up here, and so are the numbers of what turns, asks and offers in them.
using namespace en::dk;
using invented::Bytes;
using invented::flag;
using invented::handed;
using invented::is;
using invented::plain;
using invented::TalkBranch;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;
using invented::Words;

namespace {

constexpr std::int32_t kSays = 77, kOffers = 61, kClears = 62, kIf = 5, kTurns = 88, kLooks = 89;
constexpr std::int64_t kKey = 203, kFar = 202, kEnded = 204, kTop = 0x7fff'ffff;
constexpr std::int64_t kAnimation = 45'678;

struct Scripts {
  std::deque<Bytes> files;
  std::deque<Talk> talks;
  std::vector<TalkToCount> all;
  void add(std::uint32_t number, const std::vector<TalkMachine>& machines) {
    files.push_back(invented::talk(machines));
    auto t = Talk::open(files.back());
    REQUIRE(t);
    talks.push_back(std::move(*t));
    all.push_back({number, &talks.back()});
  }
};

struct Asked {
  std::vector<StepKind> kinds{{1, kTurns}, {1, kLooks}, {kIf, kLooks}};
  std::vector<std::int32_t> rows{100, 200}, texts{300};
  std::vector<PersonsTalk> people{{7, 1}, {8, 2}, {7, 2}};
  NamedStepsAsk ask() const {
    NamedStepsAsk a;
    a.kinds = kinds, a.rows = rows, a.texts = texts, a.people = people;
    a.leads.says_bank = 1, a.leads.says_kind = kSays, a.leads.if_bank = kIf;
    a.leads.choices = {{205, 1, kOffers, kClears, {}}};
    return a;
  }
};

TalkBranch to(int state, Words words = plain(1), std::vector<TalkCall> calls = {}) {
  return {std::move(words), state, std::move(calls)};
}
Words asks(std::int64_t question) { return invented::ask(question); }
TalkCall turns(Words with, Words who) { return {1, kTurns, {std::move(with), std::move(who), plain(-1)}}; }
using Questions = std::vector<std::int64_t>;

}  // namespace

TEST_CASE("named steps: whose, with which numbers, and what is asked last before them") {
  Scripts s;
  // The key leads to a machine of its own that is handed the animation, and turns at once: what counts is asked outside.
  s.add(1, {{1, {{{to(1, is(asks(kKey), 1))}}, {{to(0)}, {{6, static_cast<std::int32_t>(kTop), {plain(kAnimation)}}}}}},
            {kTop, {{{to(1)}, {turns(handed(0), plain(10'000))}}, {{to(0, is(asks(kEnded), 1))}}}}});
  // Two people's: a flag, and then how far the player is, and the step in a branch of its own; and a look with a condition.
  s.add(2, {{1, {{{to(1, flag(4'000)), to(2, is(asks(kFar), 1), {turns(plain(kAnimation), plain(10'000))})}},
                 {{to(2)}, {{kIf, kLooks, {is(asks(kKey), 1), plain(55), plain(-1)}}}},
                 {}}}});
  s.add(3, {{1, {{{to(1, is(asks(kKey), 1))}}, {{to(0)}, {turns(plain(kAnimation), plain(10'000))}}}}});
  s.add(4, {{1, {{{to(1, is(asks(kKey), 1))}}, {{to(0)}, {turns(plain(kAnimation), plain(10'000))}}}}});
  s.add(5, {{1, {{{to(1, is(asks(kKey), 1))}}, {{to(0)}, {{1, kSays, {plain(100)}}}}}}});

  const Asked asked;
  const NamedSteps got = find_named_steps(s.all, asked.ask());
  CHECK(got.scripts == 4);  // the last only speaks
  CHECK(!got.cut_short);
  REQUIRE(got.steps.size() == 6);
  const auto the = [&](std::size_t i) -> const NamedStep& { return got.steps[i].step; };

  CHECK(!the(0).another);
  CHECK(the(0).person == 7);  // and the lowest asked first
  CHECK(the(0).takes == 3);
  CHECK(the(0).numbers[0] == kAnimation);
  CHECK(the(0).numbers[1] == 10'000);
  CHECK(the(0).numbers[2] == -1);
  CHECK(!the(0).numbers[3]);
  CHECK(the(0).asks == Questions{15, kFar});  // the flag's branch comes first, so it was asked too
  CHECK(the(1).person == 7);
  CHECK(the(1).asks == Questions{kKey, kEnded}); // the talk's end leads round to the machine's beginning
  CHECK(the(2).person == 8);
  CHECK(the(2).asks == Questions{15, kFar});
  CHECK(the(3).another);  // two scripts that are nobody's, and alike
  CHECK(got.steps[3].scripts == 2);
  CHECK(got.steps[3].times == 2);
  CHECK(the(3).asks == Questions{kKey});

  CHECK(the(4).turn == 2);
  CHECK(the(4).person == 7);
  CHECK(the(5).person == 8);
  CHECK(the(4).takes == 3);
  CHECK(!the(4).numbers[0]);  // whether it is done at all isn't a number
  CHECK(the(4).numbers[1] == 55);
  CHECK(the(4).own == Questions{kKey});
  CHECK(the(4).asks == Questions{15});
}

TEST_CASE("named steps: never what speaks, offers an answer or sets a flag, and no line's or text's number") {
  Scripts s;
  s.add(1, {{1, {{{to(1)}, {{1, kSays, {plain(100)}}, {1, kOffers, {plain(1), plain(300)}}, {1, 11, {plain(4'000), plain(1)}}}},
                 {{}, {turns(plain(200), plain(300))}}}}});
  Asked asked;
  asked.kinds = {{1, kSays}, {kIf, kSays}, {1, kOffers}, {kIf, kOffers}, {1, 11}, {kIf, 11}, {6, 1}, {7, -1}, {0, kTurns}};
  for (const StepKind& k : asked.kinds) CHECK(!may_be_named(k, asked.ask().leads));
  CHECK(find_named_steps(s.all, asked.ask()).steps.empty());

  asked.kinds = {{1, kTurns}};
  CHECK(may_be_named(asked.kinds[0], asked.ask().leads));
  const NamedSteps got = find_named_steps(s.all, asked.ask());
  REQUIRE(got.steps.size() == 1);
  CHECK(got.steps[0].step.held == 0b011);
  CHECK(!got.steps[0].step.numbers[0]);
  CHECK(!got.steps[0].step.numbers[1]);
  CHECK(got.steps[0].step.numbers[2] == -1);
  CHECK(got.steps[0].step.asks.empty());

  // The game's own leads: the box with a question offers answers too.
  for (const std::int32_t kind : {1, 11, 17, 19, 149}) {
    CAPTURE(kind);
    CHECK(!may_be_named({1, kind}, talk_leads()));
    CHECK(!may_be_named({5, kind}, talk_leads()));
  }
  CHECK(may_be_named({1, 103}, talk_leads()));
  CHECK(may_be_named({5, 139}, talk_leads()));
}

TEST_CASE("named steps: ends when it was to go through more than it may") {
  Scripts s;
  s.add(1, {{1, {{{to(1, is(asks(kKey), 1))}}, {{to(0)}, {turns(plain(kAnimation), plain(10'000))}}}}});
  const Asked asked;
  const NamedSteps got = find_named_steps(s.all, asked.ask(), 1);
  CHECK(got.cut_short);
  REQUIRE(got.steps.size() == 1);  // the step is told, and what is asked before it may be missing
  CHECK(got.steps[0].step.numbers[0] == kAnimation);
  CHECK(find_named_steps({}, asked.ask()).steps.empty());
}
