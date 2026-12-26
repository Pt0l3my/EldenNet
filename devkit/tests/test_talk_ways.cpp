#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "en/dk/talk.hpp"
#include "en/dk/talk_ways.hpp"
#include "invented_talk.hpp"
#include "talk_words.hpp"

// Talks made up here, and so are the numbers of what turns, asks and offers in them.
using namespace en::dk;
using invented::both;
using invented::Bytes;
using invented::either;
using invented::flag;
using invented::handed;
using invented::is;
using invented::no;
using invented::part;
using invented::plain;
using invented::TalkBranch;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;
using invented::with;
using invented::Words;
using How = WayAsk::How;
using Number = WayAsk::Number;
using Part = WayAsk::Part;

namespace {

constexpr std::int32_t kSays = 77, kOffers = 61, kClears = 62, kIf = 5, kTurns = 88, kPlays = 90;
constexpr std::int64_t kKey = 203, kAngle = 206, kChosen = 205, kTop = 0x7fff'ffff;
constexpr std::int64_t kToTheLeft = 45'678, kToTheRight = 45'679;
constexpr std::uint8_t kPlus = 0x8c, kAtMost = 0x91, kAtLeast = 0x92, kBelow = 0x93, kAbove = 0x94, kIs = 0x95, kIsNot = 0x96;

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
  std::vector<StepKind> steps{{1, kTurns}, {kIf, kTurns}}, behind{{1, kPlays}};
  std::vector<std::int64_t> questions{kAngle};
  std::vector<std::int32_t> rows{0, 1, 100, 200}, texts{300};
  std::vector<PersonsTalk> people{{7, 1}, {8, 2}, {9, 2}};
  TalkWaysAsk ask() const {
    TalkWaysAsk a;
    a.steps = steps, a.questions = questions, a.behind = behind, a.rows = rows, a.texts = texts, a.people = people;
    a.leads.says_bank = 1, a.leads.says_kind = kSays, a.leads.if_bank = kIf;
    a.leads.choices = {{kChosen, 1, kOffers, kClears, {}}};
    return a;
  }
};

TalkBranch to(int state, Words words = plain(1), std::vector<TalkCall> calls = {}) {
  return {std::move(words), state, std::move(calls)};
}
Words asks(std::int64_t question) { return invented::ask(question); }
Words angle(std::uint8_t how, std::int64_t n) { return with(how, asks(kAngle), plain(n)); }
TalkCall turns(Words animation) { return {1, kTurns, {std::move(animation), plain(10'000), plain(-1)}}; }
TalkCall plays(std::int64_t animation) { return {1, kPlays, {plain(animation), plain(-1)}}; }
TalkCall says(std::int64_t row) { return {1, kSays, {plain(row)}}; }

WayAsk an_ask(Part part, std::int64_t question, How how, std::int64_t number, std::uint32_t its_flag = 0) {
  WayAsk a;
  a.part = part, a.how = how, a.number = Number::Whole, a.question = question, a.with = number, a.flag = its_flag;
  return a;
}
using Asks = std::vector<WayAsk>;

std::vector<TalkHeld> held(const Words& w) {
  const TalkWords::Given none;
  TalkWords words(none);
  Bytes all = w.bytes;
  all.push_back(std::byte{0xa1});
  CHECK(words.work_out(all));
  return words.held;
}
TalkHeld one(std::int64_t question, TalkHow how, std::optional<double> number, bool or_so = false, std::uint32_t its_flag = 0) {
  return {question, its_flag, how, number, or_so};
}
using Held = std::vector<TalkHeld>;

}  // namespace

TEST_CASE("talk words: what each question is held against, and what has to be so for the whole not to be") {
  CHECK(held(asks(kKey)) == Held{one(kKey, TalkHow::Bare, {})});
  CHECK(held(is(asks(kKey), 1)) == Held{one(kKey, TalkHow::Same, 1)});
  CHECK(held(with(kIsNot, asks(kKey), plain(1))) == Held{one(kKey, TalkHow::NotSame, 1)});
  CHECK(held(angle(kAbove, 90)) == Held{one(kAngle, TalkHow::Above, 90)});
  CHECK(held(with(kAtMost, plain(90), asks(kAngle))) == Held{one(kAngle, TalkHow::AtLeast, 90)});  // the number first
  CHECK(held(with(kBelow, asks(kAngle), part(2.5F))) == Held{one(kAngle, TalkHow::Below, 2.5)});
  CHECK(held(with(kAtLeast, asks(kAngle), handed(0))) == Held{one(kAngle, TalkHow::AtLeast, {})});

  CHECK(held(flag(4'000)) == Held{one(15, TalkHow::Bare, {}, false, 4'000)});
  CHECK(held(is(flag(4'000), 0)) == Held{one(15, TalkHow::Same, 0, false, 4'000)});
  CHECK(held(no(flag(4'000))) == Held{one(15, TalkHow::Same, 0, false, 4'000)});

  // Turned round by a "no", or by holding whether it is so against 0; against 1 it stays.
  CHECK(held(no(angle(kAbove, 90))) == Held{one(kAngle, TalkHow::AtMost, 90)});
  CHECK(held(is(angle(kAbove, 90), 0)) == Held{one(kAngle, TalkHow::AtMost, 90)});
  CHECK(held(is(angle(kAbove, 90), 1)) == Held{one(kAngle, TalkHow::Above, 90)});
  CHECK(held(with(kIs, plain(0), angle(kAtLeast, 90))) == Held{one(kAngle, TalkHow::Below, 90)});

  CHECK(held(both(angle(kAbove, 90), flag(4'000))) ==
        Held{one(kAngle, TalkHow::Above, 90), one(15, TalkHow::Bare, {}, false, 4'000)});
  CHECK(held(either(angle(kAbove, 90), angle(kBelow, -90))) ==
        Held{one(kAngle, TalkHow::Above, 90, true), one(kAngle, TalkHow::Below, -90, true)});
  CHECK(held(no(either(angle(kAbove, 90), angle(kBelow, -90)))) ==
        Held{one(kAngle, TalkHow::AtMost, 90), one(kAngle, TalkHow::AtLeast, -90)});

  // Reckoned with, held against each other, or asked for another question's sake: that says nothing plain.
  CHECK(held(is(with(kPlus, asks(kAngle), plain(5)), 90)) == Held{one(kAngle, TalkHow::Otherwise, {})});
  CHECK(held(with(kIs, asks(kAngle), asks(kKey))) ==
        Held{one(kAngle, TalkHow::Otherwise, {}), one(kKey, TalkHow::Otherwise, {})});
  CHECK(held(flag(asks(kKey))) == Held{one(kKey, TalkHow::Otherwise, {}), one(15, TalkHow::Bare, {})});
  CHECK(held(plain(1)).empty());

  // Kept, and held against something later.
  const TalkWords::Given none;
  TalkWords words(none);
  Bytes first = invented::kept(2, asks(kAngle)).bytes, then = with(kAbove, invented::fetched(2), plain(90)).bytes;
  CHECK(words.work_out(first));
  CHECK(words.work_out(then));
  CHECK(words.held == Held{one(kAngle, TalkHow::Bare, {}), one(kAngle, TalkHow::Above, 90)});

  // Where the game is known, nothing is kept of this.
  const TalkKnown known;
  TalkWords run(none, &known);
  CHECK(run.work_out(first));
  CHECK(run.held.empty());
}

TEST_CASE("ways to a step: what the last questions are held against, and which weren't so before it") {
  Scripts s;
  // The key, unless a flag is set; then a line, and then the turn.
  s.add(1, {{1, {{{to(2, flag(4'000)), to(1, is(asks(kKey), 1), {says(100)})}}, {{to(0)}, {turns(plain(kToTheLeft))}}, {}}}});
  const Asked asked;
  const TalkWaysFound got = find_talk_ways(s.all, asked.ask());
  CHECK(got.scripts == 1);
  CHECK(got.others == 0);
  CHECK(!got.cut_short);
  REQUIRE(got.ways.size() == 1);
  const TalkWay& way = got.ways[0].way;
  CHECK(way.step == StepKind{1, kTurns});
  CHECK(!way.another);
  CHECK(way.person == 7);
  CHECK(way.takes == 3);
  CHECK(way.numbers[0] == kToTheLeft);
  CHECK(way.numbers[1] == 10'000);
  CHECK(way.said);
  CHECK(way.asks == Asks{an_ask(Part::Before, 15, How::NotSame, 0, 4'000), an_ask(Part::Taken, kKey, How::Same, 1)});
  CHECK(got.ways[0].scripts == 1);
  CHECK(got.ways[0].times == 1);
}

TEST_CASE("ways to a step: two animations for two sides, in whoever's script, and a place that leads to neither") {
  Scripts s;
  const std::vector<TalkMachine> sides{
      {1, {{{to(1, is(asks(kKey), 1))}},
           {{to(2, either(angle(kAbove, 90), angle(kBelow, -90))), to(3)}},
           {{to(0)}, {plays(kToTheLeft), says(100)}},
           {{to(0)}, {says(100), plays(kToTheRight)}}}}};
  s.add(1, sides), s.add(5, sides);
  s.add(6, {{1, {{{to(1, angle(kAtMost, 15))}}, {{to(0)}, {plays(kToTheLeft)}}}}, {2, {{{to(1, angle(kAtLeast, 45), {says(100)})}}, {}}}});
  s.add(7, {{1, {{{to(1, is(asks(kKey), 1))}}, {{to(0)}, {plays(kToTheLeft), turns(plain(1))}}}}});  // nobody's, and no angle
  const Asked asked;
  const TalkWaysFound got = find_talk_ways(s.all, asked.ask());
  CHECK(got.scripts == 3);
  CHECK(got.others == 1);  // that turn isn't told
  REQUIRE(got.ways.size() == 6);
  const auto find = [&](bool another, std::int32_t kind, std::optional<std::int64_t> animation, How how) -> const TalkWay& {
    const auto at = std::find_if(got.ways.begin(), got.ways.end(), [&](const TalkWaysFound::Some& w) {
      return w.way.another == another && w.way.step.kind == kind && w.way.numbers[0] == animation && !w.way.asks.empty() &&
             w.way.asks[0].how == how;
    });
    REQUIRE(at != got.ways.end());
    return at->way;
  };
  for (const bool another : {false, true}) {
    CAPTURE(another);
    const TalkWay& left = find(another, kPlays, kToTheLeft, How::Above);
    REQUIRE(left.asks.size() == 2);
    CHECK(left.asks[0].either);
    CHECK(left.asks[0].part == Part::Taken);
    CHECK(left.asks[0].with == 90);
    CHECK(left.asks[1].how == How::Below);
    CHECK(left.asks[1].with == -90);
    CHECK(!left.said);  // the line comes after it
    const TalkWay& right = find(another, kPlays, kToTheRight, How::Above);
    CHECK(right.asks[0].part == Part::Before);
    CHECK(right.asks[1].part == Part::Before);
    CHECK(right.said);
  }
  CHECK(find(true, kPlays, kToTheLeft, How::AtMost).asks == Asks{an_ask(Part::Taken, kAngle, How::AtMost, 15)});
  const TalkWay& nothing = find(true, 0, std::nullopt, How::AtLeast);  // which stands for no step at all
  CHECK(nothing.step == StepKind{0, 0});
  CHECK(nothing.takes == 0);
  CHECK(nothing.asks == Asks{an_ask(Part::Taken, kAngle, How::AtLeast, 45)});
  CHECK(!got.ways[0].way.another);  // the people's first
  CHECK(got.ways.back().way.another);
}

TEST_CASE("ways to a step: over states that ask nothing, out of a machine that was called, and within other branches") {
  Scripts s;
  TalkBranch outer = to(-1, flag(4'000));
  outer.within = {to(-1, is(asks(kKey), 3)), to(1, is(asks(kKey), 4))};
  // A machine that speaks is called before the one that turns, which is handed the animation.
  s.add(1, {{1, {{{outer}},
                 {{to(2)}, {{6, 5, {}}}},
                 {{to(0)}, {{6, static_cast<std::int32_t>(kTop), {plain(kToTheLeft)}}}}}},
            {5, {{{}, {says(100)}}}},
            {kTop, {{{to(1)}, {turns(handed(0))}}, {}}}});
  // On one way there is a line and on the other there isn't.
  s.add(2, {{1, {{{to(1, is(asks(kKey), 1)), to(2, is(asks(kKey), 2))}}, {{to(3)}, {says(100)}}, {{to(3)}}, {{to(0)}, {turns(plain(-1))}}}}});
  Asked asked;
  asked.people = {{7, 1}, {8, 2}};
  const TalkWaysFound got = find_talk_ways(s.all, asked.ask());
  REQUIRE(got.ways.size() == 3);
  std::vector<TalkWay> theirs[2];
  for (const auto& w : got.ways) theirs[w.way.person - 7].push_back(w.way);
  REQUIRE(theirs[0].size() == 1);
  CHECK(theirs[0][0].numbers[0] == kToTheLeft);
  CHECK(theirs[0][0].said);
  CHECK(theirs[0][0].asks == Asks{an_ask(Part::Taken, 15, How::NotSame, 0, 4'000), an_ask(Part::Before, kKey, How::Same, 3),
                                  an_ask(Part::Taken, kKey, How::Same, 4)});
  REQUIRE(theirs[1].size() == 2);
  CHECK(theirs[1][0].said != theirs[1][1].said);
  const TalkWay& spoken = theirs[1][0].said ? theirs[1][0] : theirs[1][1];
  CHECK(spoken.asks == Asks{an_ask(Part::Taken, kKey, How::Same, 1)});
}

TEST_CASE("ways to a step: what the step asks itself, numbers that aren't told, and too much of it") {
  Scripts s;
  s.add(1, {{1, {{{to(1, both(is(asks(kChosen), 300), both(is(asks(kKey), 200), with(kBelow, asks(kKey), part(-2.5F))))) }},
                 {{}, {{kIf, kTurns, {is(flag(4'001), 0), plain(200), plain(10'000)}}}}}}});
  std::vector<TalkBranch> many;
  for (int i = 0; i < 9; ++i) many.push_back(to(-1, flag(4'100 + i)));
  many.push_back(to(1, angle(kAbove, 90)));
  for (int i = 0; i < 30; ++i) many.push_back(to(-1, is(asks(kKey), 1'000 + i)));
  many.push_back(to(2));
  s.add(2, {{1, {{many}, {{}, {turns(plain(11))}}, {{}, {turns(plain(12))}}}}});
  Asked asked;
  asked.people = {{7, 1}, {8, 2}};
  asked.questions = {kAngle, 15};  // the one for a flag can't be named
  const TalkWaysFound got = find_talk_ways(s.all, asked.ask());
  REQUIRE(got.ways.size() == 3);
  const auto of = [&](std::uint32_t person, std::optional<std::int64_t> animation) -> const TalkWay& {
    const auto at = std::find_if(got.ways.begin(), got.ways.end(), [&](const TalkWaysFound::Some& w) {
      return w.way.person == person && w.way.numbers[person == 7 ? 1 : 0] == animation;
    });
    REQUIRE(at != got.ways.end());
    return at->way;
  };
  const TalkWay& first = of(7, std::nullopt);
  CHECK(first.held == 0b010);  // a row of the sheet
  CHECK(first.takes == 3);
  REQUIRE(first.asks.size() == 4);
  for (const std::size_t i : {0, 1}) {
    CHECK(first.asks[i].how == How::Same);
    CHECK(first.asks[i].number == Number::HeldBack);
    CHECK(first.asks[i].with == 0);
  }
  CHECK(first.asks[2].how == How::Below);
  CHECK(first.asks[2].number == Number::Thousandths);
  CHECK(first.asks[2].with == -2'500);
  CHECK(first.asks[3] == an_ask(Part::Step, 15, How::Same, 0, 4'001));

  const TalkWay& few = of(8, 11);
  REQUIRE(few.asks.size() == 2);  // nine flags are one too many, so none of them is told
  CHECK(few.asks[0] == an_ask(Part::Taken, kAngle, How::Above, 90));
  CHECK(few.asks[1].question == 15);
  CHECK(few.asks[1].how == How::TooMany);
  CHECK(few.asks[1].with == 9);
  CHECK(few.asks[1].flag == 0);
  CHECK(few.left_out == 0);

  const TalkWay& long_one = of(8, 12);
  CHECK(long_one.asks.size() == TalkWay::kMostAsks);
  CHECK(long_one.left_out == 32 - TalkWay::kMostAsks);
  CHECK(long_one.asks[0] == an_ask(Part::Before, kAngle, How::Above, 90));  // what is named stays
  CHECK(long_one.asks.back().how == How::TooMany);
}

TEST_CASE("ways to a step: never what speaks, offers an answer or sets a flag, and an end to what is gone through") {
  Scripts s;
  s.add(1, {{1, {{{to(1, angle(kAbove, 90))}}, {{to(0)}, {says(100), {1, kOffers, {plain(1), plain(300)}}, {1, 11, {plain(4'000), plain(1)}}}}}}});
  Asked asked;
  asked.steps = asked.behind = {{1, kSays}, {kIf, kSays}, {1, kOffers}, {1, 11}, {kIf, 11}, {6, 1}, {7, -1}, {0, 0}};
  const TalkWaysFound got = find_talk_ways(s.all, asked.ask());
  REQUIRE(got.ways.size() == 1);
  CHECK(got.ways[0].way.step == StepKind{0, 0});
  asked.questions.clear();
  CHECK(find_talk_ways(s.all, asked.ask()).ways.empty());

  Scripts t;
  t.add(1, {{1, {{{to(1, is(asks(kKey), 1))}}, {{to(0)}, {turns(plain(1))}}}}});
  const TalkWaysFound short_one = find_talk_ways(t.all, Asked{}.ask(), 1);
  CHECK(short_one.cut_short);
  CHECK(find_talk_ways({}, Asked{}.ask()).ways.empty());
}
