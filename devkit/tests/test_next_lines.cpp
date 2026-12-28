#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"
#include "en/dk/talk_leads.hpp"
#include "invented_talk.hpp"

// Talks made up here, and so is what speaks in them: which call it is in the game's isn't known.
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
using invented::part;
using invented::plain;
using invented::still_out;
using invented::TalkBranch;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;
using invented::Words;

namespace {

constexpr std::int32_t kSays = 77, kOffers = 61, kClears = 62, kAsksYesNo = 63;  // in bank 1
constexpr std::int32_t kIf = 5;                                                // the bank whose calls ask first
constexpr std::int64_t kChosen = 205, kYesNo = 206, kListIsUp = 207;
constexpr std::int64_t kNear = 201, kTalkKey = 202, kSpoken = 203, kShop = 204;  // questions
constexpr std::int64_t kLasts = 208, kSteps = 209;  // for how long: in seconds, and thirty to a second
constexpr std::uint8_t kAbove = 0x94;
constexpr std::int64_t kTop = 0x7fff'ffff;

std::int64_t called(int n) { return kTop - n; }
TalkCall call(int n, std::vector<Words> numbers = {}) {
  return {6, static_cast<std::int32_t>(kTop - n), std::move(numbers)};
}
TalkCall set(std::int64_t which, std::int64_t on = 1) { return {1, 11, {plain(which), plain(on)}}; }
TalkCall back(std::int64_t with) { return {7, -1, {plain(with)}}; }
TalkCall says(const Words& line) { return {1, kSays, {line, plain(-1)}}; }
TalkCall says(std::int64_t line) { return says(plain(line)); }
Words asks(std::int64_t question) { return invented::ask(question); }
Words asks_with(std::int64_t question, const Words& given) { return invented::ask(question, given); }
TalkCall offers(std::int64_t answer, std::int64_t text) { return {1, kOffers, {plain(answer), plain(text), plain(-1)}}; }
TalkCall clears() { return {1, kClears}; }
// The same call, done only when `words` hold.
TalkCall only_if(const Words& words, TalkCall c) {
  c.bank = kIf;
  c.numbers.insert(c.numbers.begin(), words);
  return c;
}
TalkBranch to(int state, Words words = plain(1)) { return {std::move(words), state}; }
TalkState does(std::vector<TalkCall> calls, std::vector<TalkBranch> branches = {}) {
  return {std::move(branches), std::move(calls)};
}
TalkState waits(std::vector<TalkBranch> branches) { return {std::move(branches)}; }

using Flags = std::map<std::uint32_t, bool>;
TalkNow now(Flags flags) {
  TalkNow n;
  n.flag = [flags = std::move(flags)](std::uint32_t f) -> std::optional<bool> {
    const auto at = flags.find(f);
    return at == flags.end() ? std::nullopt : std::optional(at->second);
  };
  n.answers = {{kNear, 1}, {kTalkKey, 1, true}, {kSpoken, 1}};
  n.clocks = {{kLasts, 1}, {kSteps, 30}};
  n.says_bank = 1, n.says_kind = kSays, n.if_bank = kIf;
  n.answers.push_back({kListIsUp, 0});
  n.choices = {{kChosen, 1, kOffers, kClears, {}}, {kYesNo, 1, kAsksYesNo, 0, {1, 2}}};
  return n;
}

NextLines next(const std::vector<TalkMachine>& machines, Flags flags = {}, const NextLineLimits& limits = {}) {
  const Bytes file = invented::talk(machines);
  const auto t = Talk::open(file);
  REQUIRE(t);
  CHECK(t->amiss() == 0);
  const NextLines out = next_lines(*t, now(std::move(flags)), limits);
  for (const NextLine& l : out.lines) {
    REQUIRE(l.call < t->calls().size());
    CHECK(t->calls()[l.call].kind == kSays);
  }
  return out;
}
NextLines next(std::vector<TalkState> states, Flags flags = {}) {
  return next({TalkMachine{1, std::move(states)}}, std::move(flags));
}
std::vector<std::int64_t> lines(const NextLines& n) {
  std::vector<std::int64_t> out;
  for (const NextLine& l : n.lines) out.push_back(l.number.value_or(-1));
  return out;
}
using Lines = std::vector<std::int64_t>;

// Somebody who waits to be spoken to, says what flag 10 and then flag 11 leave to say, and sets each as it is told.
std::vector<TalkMachine> teller() {
  return {{1,
           {waits({to(1, both(asks(kNear), asks(kTalkKey)))}),
            does({call(0)}, {to(0, is(came_back(), 0)), to(0, no(still_out()))})}},
          {called(0),
           {waits({to(1, no(flag(10))), to(3, no(flag(11))), to(5)}),
            does({says(100)}, {to(2, asks(kSpoken))}),
            does({says(110), set(10)}, {to(6, asks(kSpoken))}),
            does({says(200)}, {to(4, asks(kSpoken))}),
            does({says(210), set(11)}, {to(6, asks(kSpoken))}),
            does({says(900)}, {to(6, asks(kSpoken))}),
            does({back(0)})}}};
}

}  // namespace

TEST_CASE("the next lines: the talk that would be held now, by the flags, up to where the player has to speak again") {
  const auto at = [&](bool ten, bool eleven) { return next(teller(), {{10, ten}, {11, eleven}}); };
  const NextLines first = at(false, false);
  CHECK(lines(first) == Lines{100, 110});  // and not the next talk, though its flag is set by now
  CHECK(first.why == TalkHalt::Again);
  CHECK(first.asks == kTalkKey);
  CHECK(first.state == 0);
  CHECK(first.set == Flags{{10, true}});  // held for the run alone
  CHECK(lines(at(true, false)) == Lines{200, 210});
  CHECK(lines(at(true, true)) == Lines{900});
  CHECK(at(true, true).set.empty());
}

TEST_CASE("the next lines: what isn't known stops it, and never leads it on") {
  SUBCASE("a flag nobody knows") {
    const NextLines n = next(teller(), {{11, false}});
    CHECK(n.lines.empty());
    CHECK(n.why == TalkHalt::Flag);
    CHECK(n.asks == 10);
  }
  SUBCASE("a question without an answer, behind a line that is sure") {
    const NextLines n = next({does({says(1)}, {to(1, asks(kSpoken))}), waits({to(2, asks(kShop)), to(3)}),
                              does({says(2)}), does({says(3)})});
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Asks);
    CHECK(n.asks == kShop);
    CHECK(n.state == 1);
  }
  SUBCASE("one that makes no difference doesn't") {
    const NextLines n = next({waits({to(1, both(flag(5), asks(kShop))), to(2, either(asks(kShop), no(flag(5))))}),
                              does({says(1)}), does({says(2)})},
                             {{5, false}});
    CHECK(lines(n) == Lines{2});
    CHECK(n.why == TalkHalt::Over);
  }
  SUBCASE("a step that waits for an event's flag") {
    const NextLines n = next({does({says(1)}, {to(1, flag(5))}), does({says(2)})}, {{5, false}});
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Waits);
    CHECK(n.state == 0);
  }
  SUBCASE("a flag set that can't be told") {
    const NextLines n = next({does({says(1)}, {to(1)}), does({{1, 11, {asks(kShop), plain(1)}}, says(2)})});
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Unclear);
  }
  SUBCASE("words that don't come out") {
    const NextLines n = next({waits({{Words{Bytes{std::byte{0x9b}}}, 1}}), does({says(1)})});
    CHECK(n.lines.empty());
    CHECK(n.why == TalkHalt::Odd);
  }
  SUBCASE("a call of a machine that isn't there") {
    CHECK(next({does({call(3), says(1)}, {to(0, no(still_out()))})}).why == TalkHalt::Unclear);
  }
}

TEST_CASE("the next lines: a line's number may be handed on, reckoned or not known") {
  const std::vector<TalkMachine> machines = {
      {1, {does({call(0, {plain(5000), asks(kShop)})}, {to(1, is(came_back(), 1))}), does({says(9)})}},
      {called(0),
       {does({says(handed(0)), says(invented::with(0x8c, handed(0), plain(10))), says(handed(1))}, {to(1)}),
        does({back(1)})}}};
  const NextLines n = next(machines);
  REQUIRE(n.lines.size() == 4);
  CHECK(n.lines[0].number == 5000);
  CHECK(n.lines[1].number == 5010);
  CHECK_FALSE(n.lines[2].number);  // the place in the script is told all the same
  CHECK(n.lines[3].number == 9);
  CHECK(n.lines[0].call != n.lines[1].call);
  CHECK(n.why == TalkHalt::Over);
}

TEST_CASE("the next lines: machines that are out look at their branches with those that called them") {
  // The one that called goes on when flag 7 is set, and the one it called sets it between two lines.
  const std::vector<TalkMachine> machines = {
      {1, {does({call(0)}, {to(1, flag(7)), to(2, no(still_out()))}), does({says(50)}), does({says(60)})}},
      {called(0), {does({says(1)}, {to(1)}), does({set(7)}, {to(2)}), does({says(2)}, {to(3)}), does({back(0)})}}};
  CHECK(lines(next(machines, {{7, false}})) == Lines{1, 50});  // dropped before its second
  CHECK(lines(next(machines, {{7, true}})) == Lines{1, 50});

  // While it is out it has come back with nothing.
  const std::vector<TalkMachine> choice = {
      {1, {does({call(0)}, {to(1, is(came_back(), 0)), to(2, is(came_back(), 1))}), does({says(50)}), does({says(60)})}},
      {called(0), {waits({to(1, flag(7)), to(2)}), does({back(1)}), does({back(0)})}}};
  CHECK(lines(next(choice, {{7, false}})) == Lines{50});
  CHECK(lines(next(choice, {{7, true}})) == Lines{60});
}

TEST_CASE("the next lines: branches within a branch, calls on the way, and values kept") {
  SUBCASE("the first that holds is taken, and its calls are done before what is within it") {
    TalkBranch outer{plain(1), -1, {set(3), says(1)}, {to(1, no(flag(3))), to(2, flag(3))}};
    const NextLines n = next({waits({to(1, plain(0)), outer, to(1)}), does({says(5)}), does({says(6)})}, {{3, false}});
    CHECK(lines(n) == Lines{1, 6});
  }
  SUBCASE("one that holds and leads nowhere: whether those after it are asked isn't known") {
    TalkBranch outer{plain(1), -1, {}, {to(1, plain(0))}};
    CHECK(next({waits({outer, to(1)}), does({says(5)})}).why == TalkHalt::Unclear);
    CHECK(next({waits({outer, to(1, plain(0))}), does({says(5)})}).why == TalkHalt::Waits);
  }
  SUBCASE("the talk's key, asked in one branch and used in the next") {
    const NextLines n = next({waits({to(1, both(kept(0, asks(kTalkKey)), flag(3))), to(2, fetched(0))}),
                              does({says(1)}, {to(0)}), does({says(2)}, {to(0)})},
                             {{3, false}});
    CHECK(lines(n) == Lines{2});
    CHECK(n.why == TalkHalt::Again);
  }
  SUBCASE("a flag set as a state is left counts from there") {
    TalkState first = does({says(1)}, {to(1)});
    first.ends = {set(3)};
    CHECK(lines(next({first, waits({to(2, flag(3)), to(3)}), does({says(2)}), does({says(3)})}, {{3, false}})) ==
          Lines{1, 2});
  }
  SUBCASE("what is done while a state lasts may open its own way on") {
    TalkState first = waits({to(1, flag(3))});
    first.lasts = {set(3)};
    CHECK(lines(next({first, does({says(2)})}, {{3, false}})) == Lines{2});
  }
}

TEST_CASE("the next lines: a value kept stays with its machine") {
  // Kept by a branch, and fetched by the calls of the state it leads to, and by that state's branches.
  const TalkState asks_first = waits({to(1, either(kept(0, flag(3)), plain(1)))});
  const std::vector<TalkState> later = {asks_first, does({only_if(fetched(0), says(1)), only_if(no(fetched(0)), says(2))}, {to(2, fetched(0)), to(3)}),
                                        does({says(3)}), does({says(4)})};
  CHECK(lines(next(later, {{3, true}})) == Lines{1, 3});
  CHECK(lines(next(later, {{3, false}})) == Lines{2, 4});
  // Nobody knows the flag: what it would tell is asked for by its number, however late the value is used.
  const NextLines open = next(later);
  CHECK(open.lines.empty());
  CHECK(open.why == TalkHalt::Flag);
  CHECK(open.asks == 3);

  SUBCASE("by the calls while a state lasts, which come after its branches were looked at") {
    TalkState first = waits({to(1, both(kept(4, flag(3)), flag(5)))});
    first.lasts = {only_if(fetched(4), set(5))};
    CHECK(lines(next({first, does({says(1)})}, {{3, true}, {5, false}})) == Lines{1});
    CHECK(next({first, does({says(1)})}, {{3, false}, {5, false}}).why == TalkHalt::Waits);
  }
  SUBCASE("and not with the one it calls, which has places of its own") {
    const std::vector<TalkMachine> two = {
        {1, {asks_first, does({call(0)}, {to(2, both(no(still_out()), fetched(0)))}), does({says(1)})}},
        {called(0), {waits({to(1, either(kept(0, flag(4)), plain(1)))}), does({back(0)})}}};
    CHECK(lines(next(two, {{3, true}, {4, false}})) == Lines{1});
    std::vector<TalkMachine> other = two;
    other[1].states = {waits({to(0, fetched(0))})};
    const NextLines n = next(other, {{3, true}});
    CHECK(n.why == TalkHalt::Unclear);
    CHECK(n.asks == 0xaf);
  }
  SUBCASE("a talk that comes to the same state with another value kept hasn't gone round") {
    // The first time flag 3 is clear, and the way there sets it.
    TalkState again = waits({to(1, both(kept(0, flag(3)), plain(0))), to(1)});
    const std::vector<TalkState> states = {again, does({}, {to(2, no(fetched(0))), to(3)}), does({set(3)}, {to(0)}),
                                           does({says(1)}, {to(0)})};
    const NextLines n = next(states, {{3, false}});
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Round);
  }
  SUBCASE("what the player does once, kept and used twice, is used up once") {
    const std::vector<TalkState> states = {waits({to(1, both(kept(0, asks(kTalkKey)), plain(0))), to(1, fetched(0))}),
                                           does({says(1)}, {to(0)})};
    const NextLines n = next(states);
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Again);
  }
}

TEST_CASE("the next lines: a machine that is still out has come back with no number") {
  const auto held = [](std::uint8_t how) {
    return std::vector<TalkMachine>{{1, {does({call(0)}, {to(1, invented::with(how, came_back(), plain(0)))}), does({says(1)})}},
                                    {called(0), {waits({to(1, flag(3))}), does({back(1)})}}};
  };
  // Not one, not above and not below: of these only "is not" holds while it waits.
  CHECK(next(held(0x95), {{3, false}}).why == TalkHalt::Waits);
  CHECK(next(held(0x91), {{3, false}}).why == TalkHalt::Waits);
  CHECK(next(held(kAbove), {{3, false}}).why == TalkHalt::Waits);
  CHECK(lines(next(held(0x96), {{3, false}})) == Lines{1});
  // And once it is back with a 1.
  CHECK(lines(next(held(kAbove), {{3, true}})) == Lines{1});
  CHECK(next(held(0x95), {{3, true}}).lines.empty());
}

TEST_CASE("the next lines: two things that are so or not, held against each other") {
  const auto same = [](Words a, Words b) {
    return lines(next({waits({to(1, invented::with(0x95, a, b)), to(2)}), does({says(1)}), does({says(2)})}, {{3, true}, {4, false}}));
  };
  CHECK(same(is(flag(3), 1), is(flag(4), 0)) == Lines{1});
  CHECK(same(is(flag(3), 1), is(flag(4), 1)) == Lines{2});
  CHECK(same(no(flag(4)), plain(1)) == Lines{1});
}

TEST_CASE("the next lines: a talk that goes round, and one without an end") {
  const NextLines round = next({does({says(1)}, {to(1)}), does({says(2)}, {to(0)})});
  CHECK(lines(round) == Lines{1, 2});  // each told once
  CHECK(round.why == TalkHalt::Round);

  // Each machine calls itself.
  const NextLines deep = next({{1, {does({call(0)}, {to(0, no(still_out()))})}},
                               {called(0), {does({call(0)}, {to(0, no(still_out()))})}}});
  CHECK(deep.why == TalkHalt::TooLong);
  CHECK(deep.asks == static_cast<std::int64_t>(TalkBound::Depth));

  std::vector<TalkState> many;
  for (int i = 0; i < 300; ++i) many.push_back(does({says(i)}, {to(i + 1)}));
  many.push_back(does({}));
  const NextLines long_one = next({TalkMachine{1, many}}, {}, {.max_lines = 40});
  CHECK(long_one.lines.size() == 40);
  const auto bound = [](const NextLines& n) {
    CHECK(n.why == TalkHalt::TooLong);
    return static_cast<TalkBound>(n.asks);
  };
  CHECK(bound(long_one) == TalkBound::Lines);
  CHECK(bound(next({TalkMachine{1, many}}, {}, {.max_steps = 10})) == TalkBound::Steps);
  CHECK(bound(next({TalkMachine{1, many}}, {}, {.max_work = 100})) == TalkBound::Work);
  CHECK(next(std::vector<TalkMachine>{}).why == TalkHalt::Over);
}

TEST_CASE("the next lines: time passes while nothing else goes on, up to what is waited for first") {
  const auto after = [](Words much, std::int64_t question = kLasts) {
    return invented::with(kAbove, asks(question), much);
  };
  SUBCASE("a part of a second, and then the talk") {
    const NextLines n = next({waits({to(1, after(part(1.5f)))}), does({says(1)}, {to(2, after(plain(2)))}), does({says(2)})});
    CHECK(lines(n) == Lines{1, 2});
    CHECK(n.why == TalkHalt::Over);
    CHECK(n.seconds == doctest::Approx(3.5).epsilon(0.01));  // the second state's time begins with it
  }
  SUBCASE("the shorter one comes first, wherever it stands") {
    const auto two = [&](Words first, Words second) {
      return lines(next({waits({to(1, std::move(first)), to(2, std::move(second))}), does({says(1)}), does({says(2)})}));
    };
    CHECK(two(after(plain(5)), after(part(0.25f))) == Lines{2});
    CHECK(two(after(part(0.25f)), after(plain(5))) == Lines{1});
    CHECK(two(after(part(0.25f)), after(plain(1), kSteps)) == Lines{2});  // the thirtieth part of a second
    CHECK(two(after(part(0.25f)), plain(1)) == Lines{2});                 // and what holds at once is taken at once
  }
  SUBCASE("a machine that is out has its own time, and so has the one that called it") {
    const auto dropped = [&](float inner, float outer) {
      return lines(next({{1, {does({call(0, {part(inner), plain(7)})}, {to(1, after(part(outer))), to(2, no(still_out()))}),
                              does({says(50)}), does({says(60)})}},
                         {called(0), {waits({to(1, after(handed(0)))}), does({says(handed(1))}, {to(2)}), does({back(0)})}}}));
    };
    CHECK(dropped(2.5f, 9.5f) == Lines{7, 60});
    CHECK(dropped(9.5f, 2.5f) == Lines{50});
  }
  SUBCASE("a talk that goes round in time") {
    const NextLines n = next({does({says(1)}, {to(1, after(part(0.5f)))}), does({}, {to(0, after(part(0.5f)))})});
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Round);
  }
  SUBCASE("nothing is waited for once a clock has gone by") {
    const NextLines n = next({waits({to(1, both(after(part(0.5f)), flag(5)))}), does({says(1)})}, {{5, false}});
    CHECK(n.lines.empty());
    CHECK(n.why == TalkHalt::Waits);
  }
  SUBCASE("what is reckoned with a clock goes on with it") {
    const auto waited = [](Words w) {
      const NextLines n = next({waits({to(1, std::move(w))}), does({says(1)})});
      CHECK(lines(n) == Lines{1});
      return n.seconds;
    };
    const auto near_to = [](double n) { return doctest::Approx(n).epsilon(0.01); };
    CHECK(waited(invented::with(kAbove, invented::with(0x8c, asks(kLasts), plain(1)), plain(3))) == near_to(2));
    CHECK(waited(invented::with(kAbove, plain(0), invented::with(0x8e, plain(4), asks(kLasts)))) == near_to(4));
    CHECK(waited(invented::with(kAbove, invented::with(0x90, asks(kSteps), plain(10)), plain(6))) == near_to(2));
    CHECK(waited(invented::with(kAbove, invented::with(0x8f, plain(2), asks(kLasts)), plain(6))) == near_to(3));
    CHECK(waited(invented::with(kAbove, asks(kSteps), invented::with(0x8c, asks(kLasts), plain(58)))) == near_to(2));
  }
  SUBCASE("a number with a part is a number like others") {
    const auto holds = [&](Words w) { return lines(next({waits({to(1, std::move(w)), to(2)}), does({says(1)}), does({})})) == Lines{1}; };
    CHECK(holds(invented::with(kAbove, asks(kNear), part(0.5f))));
    CHECK_FALSE(holds(invented::with(kAbove, asks(kNear), part(1.5f))));
    CHECK(holds(is(invented::with(0x8c, part(0.5f), part(1.5f)), 2)));
    CHECK(holds(is(invented::with(0x8f, part(0.5f), plain(6)), 3)));
    CHECK(holds(invented::with(kAbove, plain(0), Words{[] { Bytes b = part(0.5f).bytes; b.push_back(std::byte{0x8d}); return b; }()})));
    CHECK(holds(part(0.5f)));
  }
}

namespace {

constexpr std::int64_t kStruck = 5, kGone = 26, kFar = 1;  // questions of the talk in the game's frame, invented::framed

}  // namespace

TEST_CASE("the next lines: a talk in the frame that the game's own have comes to the key, and to what is said behind it") {
  const Bytes file = invented::talk(invented::framed(kSays));
  const auto t = Talk::open(file);
  REQUIRE(t);
  TalkNow now = talk_leads();
  now.says_kind = kSays;
  Flags flags{{kFlagAlwaysOff, false}, {kFlagAlwaysOn, true}, {10, false}, {11, false}};
  now.flag = [&](std::uint32_t f) -> std::optional<bool> {
    return flags.contains(f) ? std::optional(flags.at(f)) : std::nullopt;
  };
  const auto answer = [&](std::int64_t question, std::int64_t with, bool once = false) {
    std::erase_if(now.answers, [&](const TalkAnswer& a) { return a.question == question; });
    now.answers.push_back({question, with, once});
  };
  SUBCASE("nobody presses it") {
    const NextLines n = next_lines(*t, now);
    CHECK(n.why == TalkHalt::Waits);
    CHECK(n.lines.empty());
    CHECK(n.answered.contains(kTalkKeyAsked));
    CHECK(n.out.size() == 5);
  }
  answer(kTalkKeyAsked, 1, true);
  SUBCASE("pressed once, up to where it is asked for again") {
    const NextLines n = next_lines(*t, now);
    CHECK(lines(n) == Lines{100, 110});
    CHECK(n.why == TalkHalt::Again);
    CHECK(n.asks == kTalkKeyAsked);
    flags[10] = true;
    CHECK(lines(next_lines(*t, now)) == Lines{200, 210});
  }
  SUBCASE("struck while they wait") {
    answer(kStruck, 1);
    CHECK(lines(next_lines(*t, now)) == Lines{700});
  }
  SUBCASE("with somebody gone, or too far off") {
    answer(kGone, 1);
    CHECK(next_lines(*t, now).why == TalkHalt::Waits);
    answer(kGone, 0), answer(kFar, 11);
    const NextLines n = next_lines(*t, now);
    CHECK(n.why == TalkHalt::Round);
    CHECK(n.lines.empty());
  }
}

namespace {

constexpr std::int32_t kBegins = 90, kOver = 91;
constexpr std::int64_t kThere = 220, kLast = 221;
TalkCall begins(const Words& part) { return {1, kBegins, {part}}; }
TalkCall over(std::int64_t part) { return {1, kOver, {plain(part)}}; }
NextLines with_parts(const std::vector<TalkMachine>& machines, Flags flags = {}) {
  const Bytes file = invented::talk(machines);
  const auto t = Talk::open(file);
  REQUIRE(t);
  TalkNow n = now(std::move(flags));
  n.parts = {.begins = kBegins, .over = kOver, .there = kThere, .last = kLast};
  return next_lines(*t, n);
}

}  // namespace

TEST_CASE("the next lines: a part that no call leads to is begun by its number, and waited for until it says that it is over") {
  const Words done = no(still_out()), first_over = is(asks(kLast), 1000);
  const TalkMachine part{1000, {does({says(1)}, {to(1, is(asks(kSpoken), 1))}), does({over(1000), back(0)})}};
  const auto run = [&](std::vector<TalkState> frame, std::vector<TalkMachine> more = {}, Flags flags = {}) {
    std::vector<TalkMachine> all{{1, std::move(frame)}, part};
    all.insert(all.end(), more.begin(), more.end());
    return with_parts(all, std::move(flags));
  };
  const TalkState after = does({says(2)}, {to(9, flag(99))});  // and there it stays
  SUBCASE("by the state that waits for it") {
    CHECK(lines(run({does({begins(plain(1000))}, {to(1, first_over)}), after})) == Lines{1, 2});
  }
  SUBCASE("on the way to that state") {
    TalkBranch goes = to(1);
    goes.calls = {begins(plain(1000))};
    CHECK(lines(run({waits({goes}), waits({to(2, first_over)}), after})) == Lines{1, 2});
  }
  SUBCASE("by a state that goes on at once, and by one whose way on calls a machine that waits") {
    CHECK(lines(run({does({begins(plain(1000))}, {to(1)}), waits({to(2, first_over)}), after})) == Lines{1, 2});
    CHECK(lines(run({does({begins(plain(1000))}, {to(1)}), does({call(0)}, {to(2, done)}), after},
                    {{called(0), {waits({to(1, first_over)}), does({back(0)})}}})) == Lines{1, 2});
  }
  SUBCASE("only where the script has it") {
    const std::vector<TalkState> asked{waits({to(1, is(asks_with(kThere, plain(1000)), 1)), to(2)}),
                                       does({begins(plain(1000))}, {to(3, first_over)}), does({says(3)}, {to(9, flag(99))}), after};
    CHECK(lines(run(asked)) == Lines{1, 2});
    CHECK(lines(with_parts({{1, asked}})) == Lines{3});
    const NextLines none = with_parts({{1, {does({begins(plain(1000))}, {to(1, first_over)}), after}}});
    CHECK(none.why == TalkHalt::Waits);
    CHECK(none.lines.empty());
  }
  SUBCASE("another than the one that is over is waited for") {
    const NextLines n = run({does({begins(plain(1000))}, {to(1, is(asks(kLast), 1001))}), after});
    CHECK(n.why == TalkHalt::Waits);
    CHECK(lines(n) == Lines{1});
  }
  SUBCASE("a part within a part, and the same one twice") {
    const TalkMachine outer{1001, {does({begins(plain(1000))}, {to(1, first_over)}), does({begins(plain(1000))}, {to(2, first_over)}),
                                   does({over(1001), back(0)})}};
    CHECK(lines(run({does({begins(plain(1001))}, {to(1, is(asks(kLast), 1001))}), after}, {outer})) == Lines{1, 1, 2});
  }
  SUBCASE("a machine further out that goes on drops it") {
    const std::vector<TalkMachine> frame{{1, {does({call(0)}, {to(1, flag(7)), to(2, done)}), after, after}},
                                         {called(0), {does({begins(plain(1000))}, {to(1, first_over)}), does({back(0)})}},
                                         {1000, {does({set(7), says(1)}, {to(1, is(asks(kSpoken), 1))}), does({says(5), over(1000)})}}};
    CHECK(lines(with_parts(frame, {{7, false}})) == Lines{1, 2});
  }
  SUBCASE("one whose number isn't known halts it") {
    const NextLines n = run({does({call(0, {asks(299)})}, {to(1, done)}), after},
                            {{called(0), {does({begins(handed(0))}, {to(1, first_over)}), does({back(0)})}}});
    CHECK(n.why == TalkHalt::Unclear);
    CHECK(n.asks == static_cast<std::int64_t>(TalkUnclear::Part));
  }
}

TEST_CASE("the next lines: a machine has one part out at a time, which goes on beside it") {
  const Words done = no(still_out()), spoken = is(asks(kSpoken), 1);
  const auto passed = [](std::int64_t seconds) { return invented::with(kAbove, asks(kLasts), plain(seconds)); };
  const auto ends = [&](std::int64_t part) { return is(asks(kLast), part); };
  // Two lines, and it is over.
  const TalkMachine two{1000, {does({says(1)}, {to(1, spoken)}), does({says(2)}, {to(2, spoken)}), does({over(1000), back(0)})}};
  const TalkMachine waiting{1000, {waits({to(1, flag(5))}), does({over(1000), back(0)})}};
  const TalkMachine at_once{called(0), {does({back(0)})}};
  const TalkState after = does({says(9)}, {to(9, flag(99))});
  SUBCASE("begun again while it is out, it goes on where it is, and nothing piles up") {
    const NextLines n = with_parts({{1, {does({begins(plain(1000))}, {to(1)}), waits({to(0)})}}, waiting}, {{5, false}});
    CHECK(n.why == TalkHalt::Round);
    CHECK(lines(with_parts({{1, {does({begins(plain(1000))}, {to(2, ends(1000)), to(1)}), waits({to(0)}), after}}, two})) ==
          Lines{1, 2, 9});
  }
  SUBCASE("begun at every look") {
    TalkState every = waits({to(1, ends(1000))});
    every.lasts = {begins(plain(1000))};
    CHECK(lines(with_parts({{1, {every, after}}, two})) == Lines{1, 2, 9});
    CHECK(with_parts({{1, {every, after}}, waiting}, {{5, false}}).why == TalkHalt::Round);
  }
  SUBCASE("another comes in its place, though not in that of one that it is begun in") {
    const TalkMachine other{1001, {does({says(3)}, {to(1, spoken)}), does({over(1001), back(0)})}};
    const std::vector<TalkState> both_begun{does({begins(plain(1000))}, {to(1)}),
                                            does({begins(plain(1001))}, {to(2, ends(1001)), to(3, ends(1000))}), after,
                                            does({says(8)}, {to(9, flag(99))})};
    CHECK(lines(with_parts({{1, both_begun}, waiting, other}, {{5, false}})) == Lines{3, 9});
    // The one that is in place is gone, whatever it still would have done.
    CHECK(lines(with_parts({{1, both_begun}, waiting, other}, {{5, true}})) == Lines{3, 9});
    const TalkMachine outer{1002, {does({begins(plain(1001))}, {to(1, ends(1001))}), does({over(1002), back(0)})}};
    CHECK(lines(with_parts({{1, {does({begins(plain(1002))}, {to(1, ends(1002))}), after}}, outer, other})) == Lines{3, 9});
  }
  SUBCASE("one that says it is over and begins itself begins anew") {
    const TalkMachine again{1000, {does({says(1)}, {to(1, spoken)}), does({over(1000), begins(plain(1000))}, {to(9, flag(99))})}};
    const NextLines n = with_parts({{1, {does({begins(plain(1000))}, {to(1, ends(7))}), after}}, again});
    CHECK(n.why == TalkHalt::Round);
    CHECK(lines(n) == Lines{1});
  }
  SUBCASE("it goes on when a machine beside it comes back, or is left") {
    const std::vector<TalkState> calls{does({begins(plain(1000))}, {to(1)}), does({call(0)}, {to(2, done)}), waits({to(3, ends(1000))}),
                                       after};
    CHECK(lines(with_parts({{1, calls}, at_once, two})) == Lines{1, 2, 9});
    CHECK(lines(with_parts({{1, calls}, {called(0), {waits({to(1)}), does({back(0)})}}, two})) == Lines{1, 2, 9});
    // One without a way on doesn't wait for it, and what became of that one isn't known, as ever.
    const TalkMachine slow{1000, {does({says(1)}, {to(1, passed(5))}), does({says(2)}, {to(2, spoken)}), does({over(1000), back(0)})}};
    const NextLines n = with_parts({{1, calls}, {called(0), {does({})}}, slow});
    CHECK(n.why == TalkHalt::Unclear);
    CHECK(n.asks == 0xb9);
    CHECK(lines(n) == Lines{1});
    TalkState on_leaving = waits({to(0)}), at_every_look = waits({to(0, flag(5))});
    on_leaving.ends = at_every_look.lasts = {back(0)};
    for (const TalkState& comes_back : {on_leaving, at_every_look}) {
      CHECK(lines(with_parts({{1, calls}, {called(0), {comes_back}}, slow}, {{5, false}})) == Lines{1, 2, 9});
    }
    std::vector<TalkState> leaves = calls;
    leaves[1] = does({call(0)}, {to(2, flag(7))});
    CHECK(lines(with_parts({{1, leaves}, {called(0), {waits({to(0, flag(99))})}}, two}, {{7, true}})) == Lines{1, 2, 9});
  }
  SUBCASE("it is dropped with the one that began it, when that comes back or is left") {
    const TalkMachine begun{called(0), {does({begins(plain(1000))}, {to(1)}), does({back(0)})}};
    const std::vector<TalkState> calls{does({call(0)}, {to(1, done)}), waits({to(2, ends(1000)), to(3, passed(60))}), after,
                                       does({says(7)}, {to(9, flag(99))})};
    CHECK(lines(with_parts({{1, calls}, begun, waiting}, {{5, true}})) == Lines{7});
    // Nor is it another's that comes to the same place.
    const TalkMachine stays{called(0), {does({begins(plain(1000))}, {to(0, flag(5))})}};
    const TalkMachine slow{called(1), {waits({to(1, passed(30))}), does({back(0)})}};
    const std::vector<TalkState> two_calls{does({call(0)}, {to(1, flag(7))}), does({call(1)}, {to(2, done)}), after};
    CHECK(lines(with_parts({{1, two_calls}, stays, slow, two}, {{5, false}, {7, true}})) == Lines{1, 9});
  }
  SUBCASE("one that comes back as it begins a part leaves it to the one that called it, in place of that one's") {
    const TalkMachine other{1001, {does({says(3), set(6)}, {to(1, spoken)}), does({over(1001), back(0)})}};
    const TalkMachine begun{called(0), {waits({to(1)}), does({begins(plain(1001)), back(0)})}};
    const std::vector<TalkState> calls{does({begins(plain(1000))}, {to(1)}), does({call(0)}, {to(2, done)}), waits({to(3, ends(1001))}),
                                       after};
    const TalkMachine gone{1000, {does({says(1)}, {to(1, flag(6))}), does({says(2)}, {to(1, flag(5))})}};
    CHECK(lines(with_parts({{1, calls}, begun, gone, other}, {{5, false}, {6, false}})) == Lines{1, 3, 9});
  }
  SUBCASE("time goes on for it while the script goes round beside it") {
    const std::vector<TalkState> round{does({begins(plain(1000))}, {to(1)}), waits({to(3, ends(1000)), to(2)}), waits({to(1)}), after};
    const TalkMachine late{1000, {waits({to(1, passed(5))}), does({says(4)}, {to(2, spoken)}), does({over(1000), back(0)})}};
    const NextLines n = with_parts({{1, round}, late});
    CHECK(lines(n) == Lines{4, 9});
    CHECK(n.seconds > 5);
    CHECK(n.seconds < 6);
    CHECK(with_parts({{1, round}, waiting}, {{5, false}}).why == TalkHalt::Round);
    // Not for a clock of a state that it has left.
    const TalkMachine left{1000, {waits({to(1, flag(6)), to(1, passed(50))}), waits({to(0, flag(5))})}};
    const NextLines soon = with_parts({{1, {does({begins(plain(1000))}, {to(1)}), waits({to(2)}), does({set(6)}, {to(1)})}}, left},
                                      {{5, false}, {6, false}});
    CHECK(soon.why == TalkHalt::Round);
    CHECK(soon.seconds < 1);
  }
}

TEST_CASE("the next lines: parts begun and over in any order never pile up") {
  constexpr int kMachines = 4, kPartsOf = 3, kStates = 4;  // the machines called in one order, so that none calls itself
  std::mt19937 dice(20261228);
  const auto roll = [&](int n) { return static_cast<int>(dice() % static_cast<std::uint32_t>(n)); };
  std::map<TalkHalt, int> why;
  for (int round = 0; round < 4000; ++round) {
    std::vector<TalkMachine> all;
    for (int m = 0; m < kMachines + kPartsOf; ++m) {
      const bool part = m >= kMachines;
      TalkMachine its{part ? 1000 + m - kMachines : m == 0 ? 1 : called(m), {}};
      for (int at = 0; at < kStates; ++at) {
        std::vector<TalkCall> calls;
        const int does_it = roll(8), which = roll(kPartsOf);
        if (does_it < 2) calls.push_back(begins(plain(1000 + which)));
        if (does_it == 2) calls.push_back(over(1000 + (part ? m - kMachines : which)));
        if (does_it == 3 && m != 0) calls.push_back(back(which));
        if (does_it == 4) calls.push_back(says(m * 10 + at + 1));
        // A part calls none of them: one that it begins may, and what those begin comes in the place of its own.
        if (does_it == 5 && !part && m + 1 < kMachines) calls.push_back(call(m + 1));
        std::vector<TalkBranch> ways;
        for (int n = roll(3); n >= 0; --n) {
          const int next = roll(kStates), asked = roll(6), of = roll(kPartsOf);
          ways.push_back(asked == 0   ? to(next)
                         : asked == 1 ? to(next, is(asks(kLast), 1000 + of))
                         : asked == 2 ? to(next, invented::with(kAbove, asks(kLasts), plain(of + 1)))
                         : asked == 3 ? to(next, flag(static_cast<std::uint32_t>(of)))
                         : asked == 4 ? to(next, is(asks(kSpoken), 1))
                                      : to(next, no(flag(static_cast<std::uint32_t>(of)))));
        }
        its.states.push_back(does(std::move(calls), std::move(ways)));
      }
      all.push_back(std::move(its));
    }
    const NextLines n = with_parts(all, {{0, true}, {1, false}, {2, roll(2) == 0}});
    ++why[n.why];
    CAPTURE(round);
    REQUIRE(n.why != TalkHalt::TooLong);
  }
  CHECK(why[TalkHalt::Round] > 100);
  CHECK(why[TalkHalt::Waits] > 100);
}

TEST_CASE("the next lines: the game's frame says the same whether it calls what they talk of or begins it as a part") {
  for (const std::int64_t part : {0, 1000, 1101, 2000}) {
    CAPTURE(part);
    const Bytes file = invented::talk(invented::framed(kSays, part));
    const auto t = Talk::open(file);
    REQUIRE(t);
    TalkNow now = talk_leads();
    now.says_kind = kSays;
    std::erase_if(now.answers, [](const TalkAnswer& a) { return a.question == kTalkKeyAsked; });
    now.answers.push_back({kTalkKeyAsked, 1, true});
    for (const bool on : {false, true}) {
      now.flag = [&](std::uint32_t f) -> std::optional<bool> { return f == kFlagAlwaysOn || (f == 10 && on); };
      const NextLines n = next_lines(*t, now);
      CHECK(lines(n) == (on ? Lines{200, 210} : Lines{100, 110}));
      CHECK(n.why == TalkHalt::Again);
    }
  }
}

TEST_CASE("the next lines: whether a machine is done is one byte held against another, either way round") {
  constexpr std::uint8_t kCalled = 0xb9, kAtIt = 0xba, kSame = 0x95, kNotSame = 0x96, kAtMost = 0x91, kBelow = 0x93;
  const auto of = [](std::initializer_list<int> bytes) {
    Words w;
    for (const int b : bytes) w.bytes.push_back(static_cast<std::byte>(b));
    return w;
  };
  // One that waits for flag 3, and comes back with 1.
  const auto run = [&](const Words& asked, bool three) {
    return lines(next({{1, {does({call(0)}, {to(1, asked)}), does({says(1)})}},
                       {called(0), {waits({to(1, flag(3))}), does({back(1)})}}},
                      {{3, three}}));
  };
  const Lines none, one{1};
  for (const Words& done : {of({kCalled, kAtIt, kNotSame}), of({kAtIt, kCalled, kNotSame}),
                            no(of({kAtIt, kCalled, kSame}))}) {
    CHECK(run(done, false) == none);
    CHECK(run(done, true) == one);
  }
  for (const Words& out : {of({kCalled, kAtIt, kSame}), of({kAtIt, kCalled, kSame}), of({kCalled, kAtIt, kAtMost})}) {
    CHECK(run(out, false) == one);
  }
  CHECK(run(of({kCalled, kAtIt, kSame}), true) == one);  // it is looked at while it is at it, and is out for that long
  CHECK(run(of({kCalled, kAtIt, kBelow}), false) == none);
  CHECK(run(of({kAtIt, kAtIt, kSame}), false) == one);
  CHECK(run(is(came_back(), 1), false) == none);
  CHECK(run(is(came_back(), 1), true) == one);
  CHECK(run(is(came_back(), 0), true) == none);
  CHECK(run(no(is(came_back(), 1)), false) == one);  // no number yet, and so not that one
}

TEST_CASE("the next lines: why it isn't clear what comes next") {
  const auto why = [](std::vector<TalkMachine> machines) {
    const NextLines n = next(machines, {{3, false}});
    CHECK(n.why == TalkHalt::Unclear);
    return n.asks;
  };
  const auto code = [](TalkUnclear u) { return static_cast<std::int64_t>(u); };
  const auto one = [](std::vector<TalkState> states) { return std::vector<TalkMachine>{{1, std::move(states)}}; };
  // What a machine comes back with is asked by itself, while it is still out.
  CHECK(why({{1, {does({call(0)}, {to(0, came_back())})}}, {called(0), {waits({to(0, flag(3))})}}}) == code(TalkUnclear::Out));
  CHECK(why(one({waits({{plain(1), -1, {}, {to(1, plain(0))}}, to(1)}), does({})})) == code(TalkUnclear::Held));
  CHECK(why(one({does({{1, 11, {asks(kShop), plain(1)}}})})) == code(TalkUnclear::Flag));
  CHECK(why(one({does({call(3)})})) == code(TalkUnclear::NoMachine));
  CHECK(why({{1, {waits({{plain(1), 0, {call(0)}, {}}})}}, {called(0), {does({back(0)})}}}) == code(TalkUnclear::Called));
  CHECK(why(one({does({{1, kOffers, {asks(kShop), plain(1), plain(-1)}}})})) == code(TalkUnclear::Offer));
  // Or by the byte that put it there: a number that wasn't handed, whether a machine is out that wasn't called.
  CHECK(why(one({waits({to(0, handed(4))})})) == 0xb8);
  CHECK(why(one({waits({to(0, still_out())})})) == 0xb9);
  CHECK(why(one({waits({to(0, came_back())})})) == 0xb9);
  // One that is back with a number that isn't known is done all the same, and only what asks for the number stops there.
  const auto unknown_back = [&](const Words& asked) {
    return std::vector<TalkMachine>{{1, {does({call(0)}, {to(1, asked)}), does({says(1)})}},
                                    {called(0), {does({{7, -1, {asks(kShop)}}})}}};
  };
  CHECK(why(unknown_back(is(came_back(), 1))) == 0xb9);
  CHECK(lines(next(unknown_back(no(still_out())))) == Lines{1});
  // Or the one that couldn't work with what it had; and where a value is fetched that nobody kept.
  CHECK(why(one({waits({to(0, invented::with(0x90, plain(1), plain(0)))})})) == 0x90);
  CHECK(why(one({waits({to(0, is(fetched(2), 1))})})) == 0xb1);
  // A value kept without being known tells the same wherever it is fetched.
  CHECK(why(one({waits({to(0, both(plain(0), kept(1, handed(4)))), to(0, fetched(1))})})) == 0xb8);
  const NextLines odd = next({waits({{Words{Bytes{std::byte{0x9b}}}, 0}})});
  CHECK(odd.why == TalkHalt::Odd);
  CHECK(odd.asks == 0x9b);
}

TEST_CASE("the next lines: calls that aren't read are counted") {
  const NextLines n = next({does({{1, 5, {plain(3)}}, {5, 8, {}}, says(1), {1, 5, {plain(4)}}})});
  CHECK(lines(n) == Lines{1});
  CHECK(n.passed == std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t>{{{1, 5}, 2}, {{5, 8}, 1}});
}

namespace {

// A greeting, then a list: a talk (and only once flag 20 is set, a second one), a question of yes or no, and leave. What
// is told leads back to the list.
std::vector<TalkMachine> trader() {
  return {{1,
           {does({says(1)}, {to(1, asks(kSpoken))}),
            does({clears(), offers(1, 9001), only_if(flag(20), offers(2, 9002)), offers(7, 9007), offers(9, 9009)},
                 {to(2, no(asks(kListIsUp)))}),
            waits({to(3, is(asks(kChosen), 1)), to(4, is(asks(kChosen), 2)), to(5, is(asks(kChosen), 7)), to(8)}),
            does({says(10), says(11)}, {to(1, asks(kSpoken))}),
            does({says(20), set(21)}, {to(1, asks(kSpoken))}),
            does({says(70), {1, kAsksYesNo, {plain(8)}}}, {to(6, is(asks(kYesNo), 1)), to(7, is(asks(kYesNo), 2))}),
            does({says(71)}, {to(1, asks(kSpoken))}),
            does({says(72)}),
            does({says(90)})}}};
}

NextPassages passages(const std::vector<TalkMachine>& machines, Flags flags = {}, std::vector<std::int64_t> chosen = {},
                      const NextLineLimits& limits = {}) {
  const Bytes file = invented::talk(machines);
  const auto t = Talk::open(file);
  REQUIRE(t);
  TalkNow n = now(std::move(flags));
  n.chosen = std::move(chosen);
  return next_passages(*t, n, limits);
}
Lines behind(const NextPassages::Behind& b) {
  Lines all = lines(b.then);
  REQUIRE(b.from <= all.size());
  return Lines(all.begin() + b.from, all.end());
}

}  // namespace

TEST_CASE("the next lines: up to what the player chooses, and behind each answer up to the next choice or the end") {
  const NextPassages p = passages(trader(), {{20, true}});
  CHECK(lines(p.first) == Lines{1});
  CHECK(p.first.why == TalkHalt::Choice);
  CHECK(p.first.asks == kChosen);
  REQUIRE(p.behind.size() == 4);  // in the list's order, with the number of what each says
  const auto answer = [&](std::size_t n) { return std::pair(p.behind[n].answer.answer, p.behind[n].answer.text.value_or(-1)); };
  CHECK(answer(0) == std::pair<std::int64_t, std::int64_t>{1, 9001});
  CHECK(answer(1) == std::pair<std::int64_t, std::int64_t>{2, 9002});
  CHECK(answer(2) == std::pair<std::int64_t, std::int64_t>{7, 9007});
  CHECK(answer(3) == std::pair<std::int64_t, std::int64_t>{9, 9009});
  CHECK(behind(p.behind[0]) == Lines{10, 11});
  CHECK(p.behind[0].then.why == TalkHalt::Choice);  // the list again: another choice
  CHECK(p.behind[0].then.offered.size() == 4);
  CHECK(behind(p.behind[1]) == Lines{20});
  CHECK(p.behind[1].then.set == Flags{{21, true}});
  CHECK(behind(p.behind[2]) == Lines{70});
  CHECK(p.behind[2].then.why == TalkHalt::Choice);
  CHECK(p.behind[2].then.asks == kYesNo);
  CHECK(behind(p.behind[3]) == Lines{90});
  CHECK(p.behind[3].then.why == TalkHalt::Over);

  SUBCASE("an answer that a flag keeps off the list") {
    const NextPassages q = passages(trader(), {{20, false}});
    REQUIRE(q.behind.size() == 3);
    CHECK(q.behind[1].answer.answer == 7);
  }
  SUBCASE("a flag nobody knows: what is on the list can't be told") {
    const NextPassages q = passages(trader());
    CHECK(lines(q.first) == Lines{1});
    CHECK(q.first.why == TalkHalt::Flag);
    CHECK(q.first.asks == 20);
    CHECK(q.behind.empty());
  }
  SUBCASE("further on, with what was chosen until then") {
    const NextPassages q = passages(trader(), {{20, true}}, {1, 7});
    CHECK(lines(q.first) == Lines{1, 10, 11, 70});
    CHECK(q.first.choices == 2);
    CHECK(q.first.since == 3);
    REQUIRE(q.behind.size() == 2);
    CHECK(q.behind[0].answer.answer == 1);
    CHECK_FALSE(q.behind[0].answer.text);  // yes and no are the game's own words
    CHECK(behind(q.behind[0]) == Lines{71});
    CHECK(behind(q.behind[1]) == Lines{72});
    CHECK(q.behind[1].then.why == TalkHalt::Over);
  }
  SUBCASE("the limit on work holds for all of them") {
    const NextPassages q = passages(trader(), {{20, true}}, {}, {.max_work = p.first.work + 10});
    CHECK(lines(q.first) == Lines{1});
    REQUIRE(q.behind.size() == 4);
    for (const auto& b : q.behind) CHECK(b.then.why == TalkHalt::TooLong);
  }
}

TEST_CASE("the next lines: a choice that isn't one, and a list that can't be told") {
  SUBCASE("asked with no list begun: a question like any other") {
    const NextLines n = next({does({says(1)}, {to(1, is(asks(kChosen), 1)), to(2)}), does({says(2)}), does({says(3)})});
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Asks);
    CHECK(n.offered.empty());
  }
  SUBCASE("an answer whose number isn't known") {
    const NextLines n = next({does({says(1), {1, kOffers, {asks(kShop), plain(5)}}}, {to(1, is(asks(kChosen), 1))}), does({})});
    CHECK(n.why == TalkHalt::Unclear);
  }
  SUBCASE("put up twice before it is asked about, it stands there once, as it was last") {
    const NextLines n = next({does({offers(1, 5), clears(), offers(2, 6), offers(2, 7)}, {to(1, is(asks(kChosen), 2))}), does({})});
    CHECK(n.why == TalkHalt::Choice);
    REQUIRE(n.offered.size() == 1);
    CHECK(n.offered[0].text == 7);
  }
  SUBCASE("a list taken down for another before it is asked about: the second is the player's first choice") {
    const std::vector<TalkState> states = {does({offers(1, 5)}, {to(1)}),
                                           does({says(1), {1, kAsksYesNo}}, {to(2, is(asks(kYesNo), 1)), to(3, is(asks(kYesNo), 2))}),
                                           does({says(2)}), does({says(3)})};
    const NextLines n = next(states);
    CHECK(n.why == TalkHalt::Choice);
    CHECK(n.offered.size() == 2);
    const Bytes file = invented::talk({TalkMachine{1, states}});
    const auto t = Talk::open(file);
    REQUIRE(t);
    TalkNow chose = now({});
    chose.chosen = {2};
    const NextLines after = next_lines(*t, chose);
    CHECK(lines(after) == Lines{1, 3});
    CHECK(after.choices == 1);
    CHECK(after.since == 1);
  }
  SUBCASE("a line whose number is reckoned from the answer belongs behind it") {
    const NextPassages p = passages({{1,
                                      {does({says(1), offers(5, 9005), offers(6, 9006)}, {to(1)}),
                                       does({says(asks(kChosen))}, {to(2, is(asks(kChosen), 5)), to(3)}),
                                       does({says(50)}), does({says(60)})}}});
    CHECK(p.first.why == TalkHalt::Choice);
    REQUIRE(p.first.lines.size() == 2);
    CHECK(!p.first.lines[1].number);
    REQUIRE(p.behind.size() == 2);
    CHECK(behind(p.behind[0]) == Lines{5, 50});
    CHECK(behind(p.behind[1]) == Lines{6, 60});
  }
  SUBCASE("a line said only if something holds that isn't known") {
    const NextLines n = next({does({says(1), only_if(flag(3), says(2)), says(3)})});
    CHECK(lines(n) == Lines{1});
    CHECK(n.why == TalkHalt::Flag);
    CHECK(lines(next({does({says(1), only_if(flag(3), says(2)), says(3)})}, {{3, true}})) == Lines{1, 2, 3});
    CHECK(lines(next({does({says(1), only_if(flag(3), says(2)), says(3)})}, {{3, false}})) == Lines{1, 3});
  }
}

TEST_CASE("the next lines: what one flag more is known of never changes a line, it only adds some") {
  // Scripts at random. What is said with some flags unknown is what is said, as far as that goes, whichever those are.
  std::mt19937 rng(7);
  const auto pick = [&](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
  int further = 0, choices = 0, as_part = 0;
  for (int turn = 0; turn < 3000; ++turn) {
    const auto word = [&]() -> Words {
      const Words a = flag(1 + pick(6));
      switch (pick(7)) {
        case 0: return no(a);
        case 1: return both(a, no(flag(1 + pick(6))));
        case 2: return either(a, flag(1 + pick(6)));
        case 3: return plain(1);
        case 4: return no(still_out());
        case 5: return is(asks(kChosen), 1 + pick(2));
        default: return a;
      }
    };
    std::vector<TalkMachine> machines;
    for (int m = 0; m < 3; ++m) {
      std::vector<TalkState> states;
      const int count = 3 + pick(5);
      for (int s = 0; s < count; ++s) {
        std::vector<TalkCall> calls;
        if (pick(2) == 0) calls.push_back(says(turn * 100 + m * 20 + s));
        if (pick(3) == 0) calls.push_back(set(1 + pick(6), pick(2)));
        if (pick(6) == 0) calls.push_back(only_if(word(), says(turn * 100 + m * 20 + s + 10)));
        if (pick(4) == 0) calls.push_back(offers(1, 1)), calls.push_back(only_if(word(), offers(2, 2)));
        if (m < 2 && pick(3) == 0) calls.push_back(call(m));
        if (m > 0 && pick(4) == 0) calls.push_back(back(pick(2)));
        std::vector<TalkBranch> branches;
        for (int b = pick(4); b > 0; --b) branches.push_back(to(pick(count), word()));
        states.push_back(does(std::move(calls), std::move(branches)));
      }
      machines.push_back({m == 0 ? 1 : called(m - 1), std::move(states)});
    }
    Flags all, some;
    for (std::uint32_t f = 1; f <= 6; ++f) {
      all[f] = pick(2) == 0;
      if (pick(3) != 0) some[f] = all[f];
    }
    const NextLines known = next(machines, all);
    const Lines whole = lines(known), part = lines(next(machines, some));
    CAPTURE(turn);
    // A talk that goes round tells its lines once. A flag that isn't known may stop the run while it says them again.
    REQUIRE((part.size() <= whole.size() || known.why == TalkHalt::Round));
    const std::size_t both = std::min(part.size(), whole.size());
    CHECK(std::equal(part.begin(), part.begin() + static_cast<std::ptrdiff_t>(both), whole.begin()));
    CHECK(std::all_of(part.begin() + static_cast<std::ptrdiff_t>(both), part.end(),
                      [&](const auto& again) { return std::find(whole.begin(), whole.end(), again) != whole.end(); }));
    further += part.size() < whole.size();
    // As a part that a machine before it begins it says the same.
    std::vector<TalkMachine> parted = machines;
    const Words over_now = is(asks(kLast), 1);
    TalkBranch goes = to(1);
    goes.calls = {begins(plain(1))};
    parted.insert(parted.begin(), {5'000, {turn % 2 == 0 ? waits({goes}) : does({begins(plain(1))}, {to(2, over_now)}),
                                       waits({to(2, over_now)}), does({})}});
    const NextLines there = with_parts(parted, all);
    CHECK(lines(there) == whole);
    if (known.why == TalkHalt::Choice) CHECK(there.why == TalkHalt::Choice);
    as_part += !whole.empty();
    // Behind each answer stands what was said before the choice, and the list is the one that was up.
    const NextPassages p = passages(machines, all);
    CHECK(p.behind.empty() == (p.first.why != TalkHalt::Choice || p.first.offered.empty()));
    for (const auto& b : p.behind) {
      const Lines then = lines(b.then), before = lines(p.first);
      REQUIRE((then.size() >= before.size() || b.then.why == TalkHalt::Round));
      CHECK(std::equal(before.begin(), before.begin() + std::min(then.size(), before.size()), then.begin()));
      ++choices;
    }
  }
  CHECK(further > 100);  // the turns do tell them apart
  CHECK(as_part > 1'000);
  CHECK(choices > 100);
}
