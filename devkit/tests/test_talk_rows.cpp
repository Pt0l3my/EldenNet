#include <doctest.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/talk_rows.hpp"
#include "en/dk/talk_scripts.hpp"
#include "invented_game.hpp"
#include "invented_talk.hpp"

// Talks and rows made up here.
using namespace en::dk;
using invented::Bytes;
using invented::plain;
using invented::TalkCall;
using invented::TalkMachine;
using invented::TalkState;

namespace {

const TalkNow kLeads = [] {
  TalkNow out;
  out.says_bank = 1, out.says_kind = 77, out.if_bank = 5;
  return out;
}();

TalkCall says(const invented::Words& line) { return {1, 77, {line, plain(-1)}}; }
Bytes script(std::vector<TalkCall> calls) { return invented::talk({TalkMachine{1, {TalkState{{}, std::move(calls)}}}}); }
NamedRows named(const Bytes& bytes) {
  const auto talk = Talk::open(bytes);
  REQUIRE(talk);
  return named_rows(*talk, kLeads);
}
Bytes binder(const std::vector<std::pair<std::string, Bytes>>& scripts) {
  invented::BinderSpec b;
  std::int32_t id = 0;
  for (const auto& [name, bytes] : scripts) b.files.push_back({id++, "x\\y\\" + name, bytes, false});
  return invented::binder(b);
}

using Named = std::map<std::uint32_t, std::vector<std::int64_t>>;

}  // namespace

TEST_CASE("a talk's rows: those its calls name, each once, also by the call that asks first") {
  const NamedRows r = named(script({says(plain(30)), says(plain(10)), says(plain(30)), {1, 78, {plain(5)}},
                                    {5, 77, {invented::flag(8), plain(20), plain(-1)}}, {5, 77, {invented::flag(8)}}}));
  CHECK(r.rows == std::vector<std::int64_t>{10, 20, 30});
  CHECK(!r.unknown);
  const NamedRows with = named(script({says(plain(7)), says(invented::elsewise())}));
  CHECK(with.rows == std::vector<std::int64_t>{7});
  CHECK(with.unknown);
  CHECK(named(script({})).rows.empty());
}

TEST_CASE("whose voice it is: of the rows from a named one up to the next that any script names") {
  constexpr std::int32_t kLast = 2'147'483'647;
  const Named named = {{301, {10, 14, 90}}, {302, {12, 14, 500}}, {303, {-3, kLast, std::int64_t{1} << 40}}, {304, {}}};
  const std::vector<std::int32_t> voices = {100, 110, 120, 130, 140, 150, 160, 180, 900, 1'000, 5'005};  // no 170
  const auto by_number = [&](std::int64_t row) { return numbered_line(row, voices); };
  CHECK(talks_of_voices(named, by_number) == TalksOfVoices{{100, {301}}, {110, {301}}, {120, {302}}, {130, {302}}, {140, {301, 302}},
                                                           {150, {301, 302}}, {160, {301, 302}}, {900, {301}}});
  CHECK(!numbered_line(17, voices));
  CHECK(!numbered_line(std::int64_t{kLast} + 1, voices));
  // By a sheet: two voices a row, a row without any that lies between two, and one voice of two rows.
  using Two = std::array<std::int32_t, 2>;
  const std::map<std::int64_t, Two> sheet = {{10, {7, 8}}, {11, {0, -1}}, {12, {9, 9}}, {13, {7, 0}}, {14, {5, 0}}};
  const auto by_sheet = [&](std::int64_t row) {
    const auto at = sheet.find(row);
    return at == sheet.end() ? std::nullopt : std::optional(at->second);
  };
  CHECK(talks_of_voices({{1, {10}}, {2, {14}}}, by_sheet) == TalksOfVoices{{5, {2}}, {7, {1}}, {8, {1}}, {9, {1}}});
  // No end to the rows: as many as a run may have.
  std::vector<std::int32_t> many;
  for (std::int32_t n = 1; n < 3'000; ++n) many.push_back(n * 10);
  CHECK(talks_of_voices({{1, {5}}}, [&](std::int64_t row) { return numbered_line(row, many); }).size() == kLongestTalkRun);
}

TEST_CASE("the voices that the scripts' rows lead to, whatever number their texts have") {
  const std::vector<std::int32_t> banks = {20, 100, 110, 130, 140, 700};
  std::vector<std::int32_t> asked;
  const auto there = [&](std::int32_t voice) {
    asked.push_back(voice);
    return std::binary_search(banks.begin(), banks.end(), voice);
  };
  constexpr std::int64_t kFar = std::int64_t{1} << 40;
  CHECK(numbered_voices({{301, {10, kFar}}, {302, {11, 13, 50}}, {303, {-3, 0}}}, there) ==
        std::vector<std::int32_t>{100, 110, 130, 140});  // up to a gap, and none that no script leads to
  CHECK(asked == std::vector<std::int32_t>{100, 110, 120, 130, 140, 150, 500});
  CHECK(numbered_voices({}, there).empty());
}

TEST_CASE("talk scripts: every one there is, each once") {
  invented::Game game;
  game.put(talks_path({12, 3, 0, 0}), binder({{"t000000301.esd", script({says(plain(1))})}, {"other.txt", {}}}));
  game.put(talks_path({60, 4, 9, 11}), binder({{"t000000301.esd", script({says(plain(2))})},
                                               {"t000000303.esd", script({says(plain(3))})}, {"t000000304.esd", Bytes(40)}}));
  game.put(talks_path({61, 71, 71, 10}), Bytes(64));
  const GameFiles files = game.open();
  game.install->keep_rows();
  TalkScripts scripts;
  Named all;
  const auto look = [&] {
    all.clear();
    return scripts.each(files, [&](std::uint32_t n, const Talk& t) { CHECK(all.emplace(n, named_rows(t, kLeads).rows).second); });
  };
  CHECK(look() == 2);  // one script and one binder that can't be read
  // Each on its own: GCC 13 warns at -O1 of a map written out here (-Warray-bounds, in the copy of its lists).
  REQUIRE(all.size() == 2);
  CHECK(all.at(301) == std::vector<std::int64_t>{1});
  CHECK(all.at(303) == std::vector<std::int64_t>{3});
  CHECK(look() == 2);
  CHECK(all.size() == 2);
  // What it saw helps to find one, and one that isn't there is known to be missing.
  CHECK(scripts.script(files, 303));
  CHECK(!scripts.script(files, 305));
}
