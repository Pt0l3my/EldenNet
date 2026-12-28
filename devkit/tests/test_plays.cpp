#include <doctest.h>

#include <cstdint>
#include <vector>

#include "en/dk/plays.hpp"
#include "en/dk/script.hpp"
#include "invented_map.hpp"

// Scripts made up here.
using namespace en::dk;
using invented::Bytes;
using invented::numbers;
using invented::ScriptEvent;
using invented::ScriptStep;

namespace {

constexpr std::uint32_t kBody = 1'042'360'700, kOther = 1'042'360'701, kPlayer = 10'000;

ScriptStep play(std::uint32_t whose, std::uint32_t movement) {
  return {2003, 18, numbers({{whose, 4}, {movement, 4}, {0, 1}, {1, 1}, {0, 1}})};
}
ScriptStep turn(std::uint32_t whose, std::uint32_t to, std::uint32_t movement) {
  return {2004, 14, numbers({{whose, 4}, {to, 4}, {movement, 4}, {0, 1}})};
}

BodyPlays find(const std::vector<ScriptEvent>& events, const std::vector<ScriptEvent>& shared = {},
               const std::vector<std::uint32_t>& movements = {5'010, 5'011}, const PlayLimits& limits = {}) {
  const Bytes file = invented::script(events), other_file = invented::script(shared);
  const auto s = Script::open(file), common = Script::open(other_file);
  REQUIRE(s);
  REQUIRE(common);
  return find_plays(*s, &*common, std::vector<std::uint32_t>{kBody, 0}, movements, limits);
}

}  // namespace

TEST_CASE("plays: a body plays a movement, and turns to somebody with one") {
  const BodyPlays got = find({{50, {play(kBody, 90'100), play(kOther, 5'010), turn(kBody, kPlayer, 5'011)}},
                              {51, {turn(kBody, kOther, 0xffffffffu), turn(kOther, kBody, 3), play(kBody, 90'100),
                                    play(0, 5'010)}}});  // the last is nobody's, whoever is asked about
  CHECK(got.plays == std::vector<BodyPlay>{{kBody, 50, 2003, 18, 90'100, 0},
                                           {kBody, 50, 2004, 14, 5'011, kPlayer},
                                           {kBody, 51, 2004, 14, -1, kOther},
                                           {kBody, 51, 2003, 18, 90'100, 0}});
  CHECK(got.played == 4);
  CHECK(got.turned == 3);
  CHECK(got.named == 3);  // whoever it is
  CHECK(got.odd == 0);
}

TEST_CASE("plays: the numbers that an event is handed") {
  // The shared event has the body and the movement from the one that starts it.
  ScriptEvent shared{900, {{2003, 18, numbers({{0, 4}, {0, 4}, {0, 1}, {0, 1}, {0, 1}})}}};
  shared.puts = {{0, 0, 0, 4}, {0, 4, 4, 4}};
  const ScriptStep start{2000, 6, numbers({{0, 4}, {900, 4}, {kBody, 4}, {5'010, 4}})};
  const BodyPlays got = find({{50, {start, start}}}, {shared});
  CHECK(got.plays == std::vector<BodyPlay>{{kBody, 900, 2003, 18, 5'010, 0}});
  CHECK(got.played == 2);
}

TEST_CASE("plays: a step of another kind that has both is told by its bank and kind") {
  const BodyPlays got = find({{50,
                               {{2009, 4, numbers({{7, 4}, {5'010, 4}, {kBody, 4}})},
                                {2009, 5, numbers({{kBody, 4}, {5'012, 4}})},     // no movement that was asked about
                                {2009, 6, numbers({{kOther, 4}, {5'010, 4}})},    // nobody who was asked about
                                {2009, 7, numbers({{kBody, 4}})},
                                {2009, 8, numbers({{0, 4}, {0, 4}})}}}});
  CHECK(got.plays == std::vector<BodyPlay>{{kBody, 50, 2009, 4, 5'010, 0}});
  CHECK(got.played + got.turned + got.named == 0);
}

TEST_CASE("plays: steps that are too short are odd, and there is an end to them all") {
  const BodyPlays odd = find({{50, {{2003, 18, numbers({{kBody, 4}})},
                                    {2004, 14, numbers({{kBody, 4}, {1, 4}})}, {2003, 18, {}}}}});
  CHECK(odd.odd == 3);
  CHECK(odd.plays.empty());
  const std::vector<ScriptEvent> many{{50, {play(kBody, 1), play(kBody, 2), play(kBody, 3)}}};
  const BodyPlays two = find(many, {}, {5'010}, {.max_plays = 2});
  CHECK(two.plays.size() == 2);
  CHECK(two.cut_short);
  CHECK(find(many, {}, {5'010}, {.max_work = 2}).cut_short);
}
