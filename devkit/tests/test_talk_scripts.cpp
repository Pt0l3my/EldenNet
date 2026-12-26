#include <doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "en/dk/talk_scripts.hpp"
#include "invented_game.hpp"
#include "invented_talk.hpp"

// Maps, bodies and talks made up here.
using namespace en::dk;
using invented::Bytes;

namespace {

// A script with as many machines as the test tells it by.
Bytes script(int machines) {
  std::vector<invented::TalkMachine> all;
  for (int m = 0; m < machines; ++m) all.push_back({m + 1, {invented::TalkState{}}});
  return invented::talk(all);
}
Bytes binder(const std::vector<std::pair<std::string, Bytes>>& scripts) {
  invented::BinderSpec b;
  std::int32_t id = 0;
  for (const auto& [name, bytes] : scripts) b.files.push_back({id++, "x\\y\\" + name, bytes, false});
  return invented::binder(b);
}
std::size_t machines(const en::proto::Expected<const Talk*, Fault>& talk) {
  REQUIRE(talk);
  return (*talk)->machines().size();
}

struct Body {
  std::uint32_t entity;
  std::int32_t row, talk;
  std::uint32_t type = 2;
};
Bytes placement(const std::vector<Body>& bodies) {
  invented::PlacementSpec p;
  p.models = {{0, "m000010"}, {2, "c0000"}};
  p.parts.push_back({0, 0});
  for (const Body& b : bodies) {
    invented::PlacedPart part{b.type, 1};
    part.entity = b.entity, part.character = Placement::Character{b.row, b.talk, false, {}, false};
    p.parts.push_back(part);
  }
  return invented::placement(p);
}

}  // namespace

TEST_CASE("talk scripts: found by the talk's number, on whichever map it lies") {
  invented::Game game;
  game.put(talks_path({12, 3, 0, 0}), binder({{"t000000301.esd", script(1)}, {"t000000302.esd", script(2)}, {"other.txt", {}}}));
  game.put(talks_path({60, 4, 9, 11}), binder({{"t000000302.esd", script(5)}, {"t000000303.esd", script(3)}}), false);
  game.put(talks_path({61, 71, 71, 10}), binder({{"T123456789.esd", script(4)}, {"t000000304.esd", Bytes(40)}}));
  const GameFiles files = game.open();
  game.install->keep_rows();
  TalkScripts scripts;
  CHECK(machines(scripts.script(files, 302)) == 2);
  CHECK(machines(scripts.script(files, 303)) == 3);
  CHECK(machines(scripts.script(files, 301)) == 1);
  CHECK(machines(scripts.script(files, 123'456'789)) == 4);
  CHECK(machines(scripts.script(files, 123'456'789)) == 4);  // kept
  CHECK(scripts.script(files, 305).error().kind == FaultKind::NotFound);
  CHECK(scripts.script(files, 304).error().kind == FaultKind::Malformed);
  CHECK(machines(scripts.script(files, 303)) == 3);
  // The map that is named comes first; the first place that was found stays the one.
  TalkScripts near;
  CHECK(machines(near.script(files, 302, MapId{60, 4, 9, 11})) == 5);
  CHECK(machines(near.script(files, 301, MapId{60, 4, 9, 11})) == 1);
  CHECK(machines(near.script(files, 302, MapId{12, 3, 0, 0})) == 5);
}

TEST_CASE("talk scripts: what lies near a body comes before what lies elsewhere") {
  invented::Game game;
  game.put(talks_path({10, 0, 0, 0}), binder({{"t000000301.esd", script(1)}, {"t000000302.esd", script(1)},
                                             {"t000000303.esd", script(1)}}));
  game.put(talks_path({12, 9, 0, 0}), binder({{"t000000301.esd", script(2)}}), false);
  game.put(talks_path({60, 0, 0, 0}), binder({{"t000000302.esd", script(3)}}), false);
  game.put(talks_path({61, 10, 9, 2}), binder({{"t000000303.esd", script(4)}}), false);
  const GameFiles files = game.open();
  game.install->keep_rows();
  TalkScripts block, world, square, all;
  CHECK(machines(block.script(files, 301, MapId{12, 3, 0, 0})) == 2);
  CHECK(machines(world.script(files, 302, MapId{60, 42, 37, 0})) == 3);
  CHECK(machines(square.script(files, 303, MapId{61, 42, 37, 0})) == 4);
  CHECK(machines(all.script(files, 301)) == 1);
}

TEST_CASE("talk scripts: those that many maps share lie in a file that is no map's, after all the maps'") {
  invented::Game game;
  game.put(talks_path({0, 0, 0, 0}), binder({{"t000001000.esd", script(6)}, {"t000000301.esd", script(7)}}));
  game.put(talks_path({12, 3, 0, 0}), binder({{"t000000301.esd", script(1)}}), false);
  game.put(talks_path({0, 0, 7, 99}), binder({{"t000000401.esd", script(2)}}), false);
  game.put(talks_path({9, 99, 0, 0}), binder({{"t000000402.esd", script(3)}}), false);
  game.put(talks_path({62, 0, 0, 0}), binder({{"t000000403.esd", script(4)}}), false);
  const GameFiles files = game.open();
  game.install->keep_rows();
  TalkScripts one, near, all;
  CHECK(machines(one.script(files, 1'000)) == 6);
  CHECK(machines(one.script(files, 301)) == 1);
  CHECK(machines(near.script(files, 1'000, MapId{60, 42, 37, 0})) == 6);
  std::map<std::uint32_t, std::size_t> got;
  CHECK(all.each(files, [&](std::uint32_t talk, const Talk& t) { got.emplace(talk, t.machines().size()); }) == 0);
  CHECK(got == std::map<std::uint32_t, std::size_t>{{301, 1}, {401, 2}, {402, 3}, {403, 4}, {1'000, 6}});
}

TEST_CASE("talk scripts: a binder that can't be read is told of when the talk may lie in it") {
  invented::Game game;
  game.put(talks_path({10, 0, 0, 0}), Bytes(300));
  game.put(talks_path({12, 3, 0, 0}), binder({{"t000000301.esd", script(1)}}));
  const GameFiles files = game.open();
  game.install->keep_rows();
  TalkScripts scripts;
  CHECK(machines(scripts.script(files, 301)) == 1);
  CHECK(scripts.script(files, 302).error().kind == FaultKind::Malformed);
  CHECK(machines(scripts.script(files, 301)) == 1);
  TalkScripts bare;
  CHECK(bare.script(GameFiles(*game.install, nullptr), 301).error().kind == FaultKind::NoOodle);
}

TEST_CASE("talk scripts: whose talk it is, by the body") {
  invented::Game game;
  const MapId cave{12, 3, 0, 0}, square{60, 42, 37, 0};
  game.put(placement_path(cave), placement({{77, 500, 301}, {0, 501, 302}, {0, 502, 303}, {78, 502, 304}, {79, 503, 0},
                                            {80, 504, -1}, {81, 505, 305}, {81, 505, 306}, {90, 506, 307, 10}}));
  game.put(placement_path(square), placement({{0, 900, 401}}));
  game.put(placement_path({60, 21, 18, 1}), placement({{0, 901, 402}}));
  game.put(placement_path({60, 10, 9, 2}), placement({{95, 902, 403}}));
  game.put(placement_path({12, 4, 0, 0}), Bytes(300));
  const GameFiles files = game.open();
  Standing standing;
  const auto of = [&](MapId map, std::uint32_t entity, std::uint32_t row) {
    const auto talk = standing.talk_of(files, map, entity, row);
    REQUIRE(talk);
    return talk->has_value() ? static_cast<std::int64_t>(**talk) : -1;
  };
  CHECK(of(cave, 77, 500) == 301);
  CHECK(of(cave, 77, 0) == 301);
  CHECK(of(cave, 77, 501) == -1);  // the entity is somebody else's there
  CHECK(of(cave, 0, 501) == 302);
  CHECK(of(cave, 0, 502) == -1);  // two of them
  CHECK(of(cave, 78, 502) == 304);
  CHECK(of(cave, 79, 503) == 0);
  CHECK(of(cave, 80, 504) == 0);
  CHECK(of(cave, 81, 505) == -1);  // one entity, two bodies
  CHECK(of(cave, 90, 506) == -1);  // set aside
  CHECK(of(cave, 0, 507) == -1);
  CHECK(of({13, 0, 0, 0}, 77, 500) == -1);  // no such map
  CHECK(of(square, 0, 900) == 401);
  CHECK(of(square, 95, 902) == 403);  // in the square of 1,024 m over it
  CHECK(of({60, 21, 18, 1}, 95, 902) == 403);
  CHECK(of(square, 0, 901) == -1);  // by its row alone, on its own map only
  CHECK(standing.talk_of(files, {12, 4, 0, 0}, 1, 2).error().kind == FaultKind::Malformed);
  CHECK(map_of_block(0x3c2a'2400) == MapId{60, 42, 36, 0});
}

TEST_CASE("talk scripts: everybody on every map who has a talk, each pair of a talk and a row once") {
  invented::Game game;
  game.put(placement_path({12, 3, 0, 0}), placement({{77, 500, 301}, {0, 501, 0}, {0, 502, -1}, {0, 503, 303, 10}}));
  game.put(placement_path({60, 42, 36, 0}), placement({{78, 500, 301}, {79, 499, 301}, {0, -1, 300}}));
  game.put(placement_path({61, 3, 4, 12}), Bytes(300));
  const GameFiles files = game.open();
  game.install->keep_rows();
  const TalkingBodies all = talking_bodies(files);
  CHECK(all.bodies == std::vector<TalkingBody>{{300, -1}, {301, 499}, {301, 500}});
  CHECK(all.maps == 2);
  CHECK(all.unread == 1);
}
