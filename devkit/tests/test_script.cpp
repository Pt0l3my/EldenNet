#include <doctest.h>

#include <algorithm>
#include <optional>
#include <set>

#include "en/dk/fights.hpp"
#include "en/dk/flags.hpp"
#include "en/dk/script.hpp"
#include "invented_map.hpp"

using namespace en::dk;
using invented::Bytes;
using invented::numbers;
using invented::ScriptEvent;
using invented::ScriptStep;

namespace {

Script good(const Bytes& bytes, const ScriptLimits& limits = {}) {
  auto s = Script::open(bytes, limits);
  if (!s) FAIL(describe(s.error()));
  return std::move(*s);
}
std::optional<FaultKind> refused(const Bytes& bytes, const ScriptLimits& limits = {}) {
  const auto s = Script::open(bytes, limits);
  return s ? std::nullopt : std::optional(s.error().kind);
}

// The steps this reader knows, with invented numbers.
ScriptStep bar(std::uint32_t entity, std::uint32_t name, std::uint32_t shown = 1) {
  return {2003, 11, numbers({{shown, 1}, {entity, 4}, {0, 2}, {name, 4}})};
}
ScriptStep fall(std::uint32_t entity, std::uint32_t kind = 12) { return {2003, kind, numbers({{entity, 4}, {3, 1}})}; }
ScriptStep flag(std::uint32_t number, std::uint32_t on = 1, std::uint32_t of = 0, std::uint32_t kind = 66) {
  return {2003, kind, numbers({{of, 1}, {number, 4}, {on, 1}})};
}
ScriptStep other(std::uint32_t kind = 0) { return {1001, kind, numbers({{4, 4}})}; }
ScriptStep start(std::uint32_t event, std::initializer_list<std::uint32_t> given = {}, bool shared = false) {
  ScriptStep s{2000, shared ? 6u : 0u, numbers({{0, 4}, {event, 4}})};
  for (const std::uint32_t n : given) {
    const Bytes more = numbers({{n, 4}});
    s.numbers.insert(s.numbers.end(), more.begin(), more.end());
  }
  return s;
}

using Row = std::tuple<Fight::What, std::uint32_t, std::uint32_t, std::uint32_t, bool>;  // event, character, number, after
constexpr auto kBar = Fight::What::Bar;
constexpr auto kFall = Fight::What::Fall;
std::vector<Row> rows(const Fights& f) {
  std::vector<Row> out;
  for (const Fight& x : f.fights) out.push_back({x.what, x.event, x.entity, x.number, x.after});
  return out;
}
Fights read(const std::vector<ScriptEvent>& events, const std::vector<ScriptEvent>* shared = nullptr,
            const FightLimits& limits = {}) {
  const Bytes file = invented::script(events), other_file = shared != nullptr ? invented::script(*shared) : Bytes{};
  const Script s = good(file);
  if (shared == nullptr) return read_fights(s, nullptr, limits);
  const Script common = good(other_file);
  return read_fights(s, &common, limits);
}

}  // namespace

TEST_CASE("script: the events, their steps and what is put into them") {
  invented::Rng rng(43);
  for (int round = 0; round < 40; ++round) {
    std::vector<ScriptEvent> want(rng() % 12);
    std::uint32_t number = 0;
    for (ScriptEvent& e : want) {
      e.number = number += 1 + static_cast<std::uint32_t>(rng() % 1000);
      for (std::uint32_t i = 0; i < rng() % 6; ++i) {
        ScriptStep s{static_cast<std::uint32_t>(rng() % 3000), static_cast<std::uint32_t>(rng() % 99), {}};
        for (std::uint32_t n = 0; n < rng() % 5; ++n) {
          const Bytes four = numbers({{rng(), 4}});
          s.numbers.insert(s.numbers.end(), four.begin(), four.end());
        }
        if (!s.numbers.empty() && rng() % 2 == 0) {
          e.puts.push_back({static_cast<std::uint32_t>(e.steps.size()), 0, static_cast<std::uint32_t>(rng() % 64),
                            static_cast<std::uint32_t>(1 + rng() % s.numbers.size())});
        }
        e.steps.push_back(std::move(s));
      }
    }
    std::shuffle(want.begin(), want.end(), rng);
    const Bytes file = invented::script(want);
    CHECK(looks_like_script(file));
    const Script s = good(file);
    CHECK(s.version() == 0xcd);
    CHECK(s.amiss() == 0);
    REQUIRE(s.events().size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
      const Script::Event& e = s.events()[i];
      CHECK(e.number == want[i].number);
      CHECK(s.find(e.number) == &e);
      REQUIRE(e.steps == want[i].steps.size());
      for (std::size_t k = 0; k < e.steps; ++k) {
        CHECK(s.steps_of(e)[k].bank == want[i].steps[k].bank);
        CHECK(s.steps_of(e)[k].kind == want[i].steps[k].kind);
        CHECK(std::ranges::equal(s.steps_of(e)[k].numbers, want[i].steps[k].numbers));
      }
      REQUIRE(e.puts == want[i].puts.size());
      for (std::size_t k = 0; k < e.puts; ++k) {
        CHECK(s.puts_of(e)[k].step == want[i].puts[k].step);
        CHECK(s.puts_of(e)[k].from == want[i].puts[k].from);
        CHECK(s.puts_of(e)[k].bytes == want[i].puts[k].bytes);
      }
    }
    CHECK(s.find(number + 1) == nullptr);
  }
}

TEST_CASE("script: what is wrong is refused, and a gap is told") {
  const Bytes file = invented::script({{7, {bar(1, 2), other()}, {{0, 4, 0, 4}}}, {9, {other()}, {}}});
  constexpr std::size_t kEvents = 0x90, kSteps = kEvents + 2 * 0x30, kPuts = kSteps + 3 * 0x20;
  const auto with = [&](std::size_t at, std::uint64_t value, unsigned bytes) {
    Bytes b = file;
    invented::set(b, at, value, bytes);
    return b;
  };
  CHECK_FALSE(refused(file));
  CHECK(refused(Bytes(file.begin(), file.begin() + 0x8f)) == FaultKind::Malformed);
  CHECK(refused(with(0, 'X', 1)) == FaultKind::Malformed);
  CHECK(refused(with(4, 1, 1)) == FaultKind::Unsupported);
  CHECK(refused(with(5, 0, 1)) == FaultKind::Unsupported);
  CHECK(refused(with(0x0c, file.size() + 1, 4)) == FaultKind::Malformed);
  for (const std::size_t table : {std::size_t{0x10}, std::size_t{0x20}, std::size_t{0x50}, std::size_t{0x70}}) {
    CHECK(refused(with(table, 1'000'000, 8)));                      // more than there are
    CHECK(refused(with(table, ~std::uint64_t{0}, 8)));
    CHECK(refused(with(table + 8, file.size() + 1, 8)) == FaultKind::Malformed);
    CHECK(refused(with(table + 8, ~std::uint64_t{0} - 8, 8)) == FaultKind::Malformed);
  }
  CHECK(refused(with(kEvents, 1ull << 32, 8)) == FaultKind::Malformed);  // an event's number of more than 32 bits
  CHECK(refused(with(kEvents + 8, 3, 8)) == FaultKind::Malformed);       // steps that another event has
  CHECK(refused(with(kEvents + 16, 0x21, 8)) == FaultKind::Malformed);   // a place within a step
  CHECK(refused(with(kEvents + 0x30 + 16, 0x60, 8)) == FaultKind::Malformed);
  CHECK(refused(with(kSteps + 8, 1'000, 8)) == FaultKind::Malformed);    // numbers beyond the last one
  CHECK(refused(with(kSteps + 16, 1'000, 4)) == FaultKind::Malformed);
  CHECK(refused(with(kPuts, 2, 8)) == FaultKind::Malformed);             // into a step the event doesn't have
  CHECK(refused(with(kPuts + 8, 13, 8)) == FaultKind::Malformed);        // over the end of the step's numbers
  CHECK(refused(with(kPuts + 16, 1ull << 40, 8)) == FaultKind::Malformed);
  CHECK(refused(file, {.max_events = 1}) == FaultKind::TooLarge);
  CHECK(refused(file, {.max_steps = 2}) == FaultKind::TooLarge);
  CHECK(refused(file, {.max_puts = 0}) == FaultKind::TooLarge);

  CHECK(good(file).amiss() == 0);
  // Fewer events than there are steps for: well formed, and not what the game's own files are.
  CHECK(good(with(0x10, 1, 8)).amiss() > 0);
  CHECK(good(with(kEvents + 0x30 + 16, 0x20, 8)).amiss() > 0);
  CHECK(script_header(file).size() == 16);
  CHECK(script_header(file)[0] == 2);
  CHECK(script_header(file)[2] == 3);
  CHECK(script_header(Bytes(file.begin(), file.begin() + 0x20)).empty());
}

TEST_CASE("fights: the bar an event shows, and the flags set at the fall") {
  const Fights f = read({
      {0, {start(10), start(11)}, {}},
      {10, {other(), bar(5'000'800, 904'000'001), bar(5'000'800, 904'000'001), bar(5'000'800, 904'000'001, 0)}, {}},
      {11, {flag(5'000'801), fall(5'000'800), flag(5'000'800), flag(9'101), flag(77, 0), flag(78, 1, 1), other(),
             flag(79, 1, 3), flag(80, 1, 7, 50), {2003, 2, numbers({{81, 4}, {1, 1}})}}, {}},
      {12, {flag(5)}, {}},  // sets a flag, and settles nobody's death
  });
  CHECK(rows(f) == std::vector<Row>{{kBar, 10, 5'000'800, 904'000'001, false},
                                    {kFall, 11, 5'000'800, 5'000'801, false},
                                    {kFall, 11, 5'000'800, 5'000'800, true},
                                    {kFall, 11, 5'000'800, 9'101, true},
                                    {kFall, 11, 5'000'800, 81, true}});
  CHECK(f.fights.back().kind == 2);
  CHECK(f.fights[1].kind == 66);
  CHECK(f.fights[0].kind == 11);
  CHECK(f.hidden == 1);
  CHECK(f.falls == 1);
  CHECK(f.runs == 4);
  CHECK((f.lost == 0 && f.short_of == 0 && f.nameless == 0 && !f.cut_short));
  CHECK(f.odd == 1);  // a flag of the third sort; the fiftieth act isn't one that is known to set any
}

TEST_CASE("fights: another act that sets something is told apart by its kind") {
  const Fights f = read({{0, {fall(800), flag(800, 1, 0, 70), flag(12, 1, 0, 71)}, {}}});
  REQUIRE(f.fights.size() == 2);
  CHECK(f.fights[0].kind == 70);
  CHECK(f.fights[1].kind == 71);
  CHECK(f.fights[1].number == 12);
}

TEST_CASE("fights: numbers handed over, in the map's own events and in those that every map shares") {
  // The shared event: X0 the flag, X4 the character; a second one shows a bar for X8 with the name of X0.
  const std::vector<ScriptEvent> shared = {
      {90'000'100, {other(), fall(1, 15), flag(2)}, {{1, 0, 4, 4}, {2, 4, 0, 4}}},
      {90'000'200, {bar(1, 2)}, {{0, 12, 0, 4}, {0, 4, 8, 4}}},
      {90'000'300, {bar(3, 4)}, {}},  // nobody starts it, so no map has it
  };
  const Fights f = read({{0, {start(20, {800, 904'000'002}), start(20, {810, 904'000'003}), start(30, {820}),
                              start(90'000'200, {904'000'005, 0, 840}, true)}, {}},
                         {20, {bar(9, 9)}, {{0, 4, 0, 4}, {0, 12, 4, 4}}},
                         // One event hands on what it was given, beside a number of its own.
                         {30, {start(90'000'100, {6'000, 0}, true)}, {{0, 12, 0, 4}}}},
                        &shared);
  CHECK(rows(f) == std::vector<Row>{{kBar, 20, 800, 904'000'002, false},
                                    {kBar, 20, 810, 904'000'003, false},
                                    {kFall, 90'000'100, 820, 6'000, true},
                                    {kBar, 90'000'200, 840, 904'000'005, false}});
  CHECK((f.lost == 0 && f.short_of == 0 && f.odd == 0 && !f.cut_short));
}

TEST_CASE("fights: a fall without a flag, and what can't be read, are told") {
  const Fights f = read({{0, {start(5), start(99), start(6, {1}), start(90'000'100, {}, true), {2000, 0, numbers({{0, 4}})}}, {}},
                         {5, {fall(800), bar(0, 904'000'001), bar(800, 0), {2003, 11, numbers({{1, 1}, {800, 4}})}}, {}},
                         {6, {bar(1, 2), {2003, 66, numbers({{0, 4}, {1, 4}, {2, 4}, {3, 4}})}}, {{0, 4, 4, 4}}}});
  CHECK(rows(f) == std::vector<Row>{{kFall, 5, 800, 0, false}});
  CHECK(f.lost == 2);      // 99, and a shared one with nothing shared to hand
  CHECK(f.nameless == 2);
  CHECK(f.short_of == 1);
  CHECK(f.odd == 3);
}

TEST_CASE("fights: events that start each other end somewhere") {
  // 0 starts 1, which starts itself and 2, which starts 1 again.
  const std::vector<ScriptEvent> round = {{0, {start(1)}, {}}, {1, {bar(800, 7), start(1), start(2)}, {}}, {2, {start(1), start(1)}, {}}};
  const Fights f = read(round);
  CHECK(rows(f) == std::vector<Row>{{kBar, 1, 800, 7, false}});
  CHECK(f.cut_short);
  CHECK(read(round, nullptr, {.max_work = 3}).cut_short);
  CHECK(read({{0, {bar(1, 2), bar(3, 4)}, {}}}, nullptr, {.max_fights = 1}).fights.size() == 1);
}

TEST_CASE("fights: a file can't ask for work without an end") {
  // A thousand falls beside a thousand flags, all of them the same: a million pairs that make one row.
  ScriptEvent many{0, {}, {}};
  for (int i = 0; i < 1000; ++i) many.steps.push_back(fall(800)), many.steps.push_back(flag(5));
  CHECK(read({many}, nullptr, {.max_work = 100'000}).cut_short);
  CHECK_FALSE(read({many}).cut_short);
  // One step with much that is put into it, over and over.
  ScriptEvent heavy{1, {bar(1, 2)}, std::vector<Script::Put>(1000, {0, 4, 0, 4})};
  const std::vector<ScriptEvent> file = {{0, std::vector<ScriptStep>(1000, start(1, {800})), {}}, heavy};
  CHECK(read(file, nullptr, {.max_work = 100'000}).cut_short);
  const Fights f = read(file);
  CHECK(rows(f) == std::vector<Row>{{kBar, 1, 800, 2, false}});
  CHECK_FALSE(f.cut_short);
}

namespace {

ScriptStep range(std::uint32_t first, std::uint32_t last, std::uint32_t on, std::uint32_t kind = 22) {
  return {2003, kind, numbers({{first, 4}, {last, 4}, {on, 1}})};
}
ScriptStep start_as(std::uint32_t slot, std::uint32_t event, bool shared = false) {
  return {2000, shared ? 6u : 0u, numbers({{slot, 4}, {event, 4}})};
}
constexpr auto kAlone = FlagPlace::How::Alone;
constexpr auto kRange = FlagPlace::How::Range;
constexpr auto kOneOf = FlagPlace::How::OneOfRange;
FlagPlaces find(const std::vector<std::uint32_t>& flags, const std::vector<ScriptEvent>& events,
                const std::vector<ScriptEvent>& shared = {}, const FlagLimits& limits = {}) {
  const Bytes file = invented::script(events), other_file = invented::script(shared);
  const Script s = good(file), common = good(other_file);
  return find_flag_places(s, &common, flags, limits);
}

}  // namespace

TEST_CASE("flags: each place that sets a flag asked about or takes it back, and no other flag") {
  const FlagPlaces f = find({9'101, 310, 0, 700, 77}, {
      {0, {start(10), start(11)}, {}},
      {10, {flag(9'101), flag(9'101), other(), flag(9'102), flag(0), flag(310, 0)}, {}},
      {11, {flag(310), {2003, 2, numbers({{700, 4}, {1, 1}})}, flag(77, 1, 0, 50), flag(310, 1, 3)}, {}},
      {12, {fall(9'101), bar(310, 700), {1003, 66, numbers({{0, 1}, {9'101, 4}, {1, 1}})}}, {}},  // they set none
  });
  CHECK(f.places == std::vector<FlagPlace>{{9'101, 10, true, kAlone, 66, 9'101, 9'101},
                                           {310, 10, false, kAlone, 66, 310, 310},
                                           {310, 11, true, kAlone, 66, 310, 310},
                                           {700, 11, true, kAlone, 2, 700, 700},
                                           {77, 11, true, kAlone, 50, 77, 77}});  // whether that kind does, a caller judges
  CHECK(f.alone == 7);
  CHECK(f.odd == 1);
  CHECK(f.runs == 4);
  CHECK((f.ranges == 0 && f.odd_ranges == 0 && f.own == 0 && f.lost == 0 && f.short_of == 0 && !f.cut_short));
  CHECK(find({}, {{0, {flag(0), flag(5), range(0, 10, 1)}, {}}}).places.empty());
}

TEST_CASE("flags: a range sets or takes back every flag from its first to its last") {
  const FlagPlaces f = find({99, 100, 150, 200, 201}, {{5, {range(100, 200, 0), range(200, 300, 1, 63), range(99, 99, 1, 17),
                                                          range(200, 100, 1), range(1, 500, 2), {2003, 22, numbers({{1, 4}, {500, 4}})}}, {}}});
  CHECK(f.places == std::vector<FlagPlace>{{100, 5, false, kRange, 22, 100, 200},
                                           {150, 5, false, kRange, 22, 100, 200},
                                           {200, 5, false, kRange, 22, 100, 200},
                                           {200, 5, true, kRange, 63, 200, 300},
                                           {201, 5, true, kRange, 63, 200, 300},
                                           {99, 5, true, kOneOf, 17, 99, 99}});
  CHECK(f.ranges == 3);
  CHECK(f.odd_ranges == 3);
  CHECK((f.alone == 0 && f.odd == 0));
}

TEST_CASE("flags: numbers handed over, and the flags that are the event's own") {
  const std::vector<ScriptEvent> shared = {
      {90'000'100, {flag(1), range(1, 2, 0)}, {{0, 4, 0, 4}, {1, 0, 4, 4}, {1, 4, 8, 4}}},
      {90'000'200, {flag(9'104)}, {}},  // nobody starts it, so no map has it
  };
  const FlagPlaces f = find({9'104, 9'410, 9'411, 612, 600}, {
      {0, {start(90'000'100, {9'104, 9'400, 9'410}, true), start(90'000'100, {8, 9'411, 9'500}, true),
           start_as(12, 600), start_as(0, 600)}, {}},
      {600, {flag(5, 1, 1), flag(5, 0, 2)}, {}},
      {700, {flag(1)}, {{0, 4, 0, 4}}},  // the game starts it, and hands over nothing
  }, shared);
  CHECK(f.places == std::vector<FlagPlace>{{9'104, 90'000'100, true, kAlone, 66, 9'104, 9'104},
                                           {9'410, 90'000'100, false, kRange, 22, 9'400, 9'410},
                                           {9'411, 90'000'100, false, kRange, 22, 9'411, 9'500},
                                           {600, 600, true, kAlone, 66, 600, 600},
                                           {612, 600, false, kAlone, 66, 612, 612},
                                           {600, 600, false, kAlone, 66, 600, 600}});
  CHECK(f.own == 2);
  CHECK(f.short_of == 1);
}

TEST_CASE("flags: a file can't ask for work without an end") {
  const std::vector<ScriptEvent> round = {{0, {start(1)}, {}}, {1, {flag(7), start(1), start(2)}, {}}, {2, {start(1), start(1)}, {}}};
  CHECK(find({7}, round).places.size() == 1);
  CHECK(find({7}, round).cut_short);
  std::vector<std::uint32_t> flags(1000);
  for (std::uint32_t i = 0; i < 1000; ++i) flags[i] = i + 1;
  const std::vector<ScriptEvent> wide = {{0, std::vector<ScriptStep>(1000, range(1, 1000, 1)), {}}};
  CHECK_FALSE(find(flags, wide).cut_short);
  CHECK(find(flags, wide).places.size() == 1000);
  CHECK(find(flags, wide, {}, {.max_work = 100'000}).cut_short);
  const FlagPlaces few = find(flags, wide, {}, {.max_places = 10});
  CHECK((few.cut_short && few.places.size() == 10));
}
