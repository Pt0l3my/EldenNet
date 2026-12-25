#include <doctest.h>

#include <cstdint>
#include <vector>

#include "en/dk/model_count.hpp"
#include "invented_game.hpp"

// Characters made up here, of a few triangles each.
using namespace en::dk;
using invented::Bytes;
using invented::ModelSpec;

namespace {

constexpr Point kOne{1, 1, 1};

invented::Mesh piece(std::uint32_t triangles, std::uint32_t weighted, std::int32_t joint) {
  invented::Mesh m;
  m.corners = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
  invented::Set s;
  for (std::uint32_t i = 0; i < triangles; ++i) s.numbers.insert(s.numbers.end(), {0, 1, 2});
  m.sets = {s};
  m.weighted = weighted, m.joint = joint;
  return m;
}

Bytes binder(std::vector<Bytes> files) {
  invented::BinderSpec b;
  for (Bytes& f : files) {
    const auto n = static_cast<std::int32_t>(b.files.size());
    b.files.push_back({n, "x" + std::to_string(n), std::move(f), false});
  }
  return invented::binder(b);
}

}  // namespace

TEST_CASE("the models' count: pieces, corners, triangles, and what hangs on a joint") {
  invented::Game game;
  ModelSpec first;
  // The third joint hangs on the second, and that one on the first, which alone lies elsewhere; the fourth on none.
  first.joints = {{{0, 2, 0}, {}, kOne, -1}, {{}, {}, kOne, 0}, {{}, {}, kOne, 1}, {{}, {}, kOne, -1}};
  first.meshes = {piece(2, 1, 0), piece(1, 0, 2), piece(1, 0, 3), piece(1, 0, -1), piece(1, 0, 4), piece(1, 7, 0)};
  ModelSpec second;
  second.joints = {{{}, {}, kOne, 1}, {{}, {}, kOne, 0}};  // round in circles
  second.meshes = {piece(3, 0, 0), piece(10'001, 0, 1)};
  second.meshes[0].sets[0].numbers[4] = 9;  // a corner that isn't there
  game.put(character_model_path(7), binder({Bytes(20), invented::model(first)}));
  game.put(character_model_path(2'100), binder({invented::model(second), invented::model(first)}));
  game.put(character_model_path(3'000), binder({Bytes(20)}));
  game.put(character_model_path(4'000), Bytes(200));
  game.put(character_model_path(9'999), binder({invented::model({.version = 0x10000})}));
  const GameFiles files = game.open();
  const auto c = count_models(files, 200);
  REQUIRE(c);
  CHECK(c->there == 5);
  CHECK(c->taken == 5);
  CHECK(c->unread == 2);
  CHECK(c->why[static_cast<std::size_t>(FaultKind::Malformed)] == 1);
  CHECK(c->why[static_cast<std::size_t>(FaultKind::Unsupported)] == 1);
  CHECK(c->without == 1);
  CHECK(c->several == 1);
  CHECK(c->pieces == 8);
  CHECK(c->most_pieces == 6);
  CHECK(c->corners == 7 * 3);
  CHECK(c->most_corners == 6 * 3);
  CHECK(c->triangles == 7 + 10'001);
  CHECK(c->most_triangles == 10'001);
  CHECK(c->sizes == std::array<std::uint32_t, kModelSizes>{1, 1, 0, 0, 0});
  CHECK(c->broken == 1);
  CHECK(c->broken_why[static_cast<std::size_t>(FaultKind::Malformed)] == 1);
  CHECK(c->weighted == 1);
  CHECK(c->hanging == 6);
  CHECK(c->other == 1);
  CHECK(c->on_joint == 4);
  CHECK(c->on_none == 1);
  CHECK(c->on_missing == 1);
  CHECK(c->moved == 3);
  CHECK(c->joints == 6);
  CHECK(c->most_joints == 4);

  const auto few = count_models(files, 2);  // the first of five, and the third
  REQUIRE(few);
  CHECK(few->there == 5);
  CHECK(few->taken == 2);
  CHECK(few->pieces == 6);
  CHECK(few->without == 1);
  CHECK(count_models(files, 0).error().kind == FaultKind::NotFound);
}

TEST_CASE("the models' count: without the player's Oodle nothing opens, and it says why") {
  invented::Game game;
  game.put(character_model_path(1), binder({invented::model({})}));
  const auto c = count_models(game.open(false), 200);
  REQUIRE(c);
  CHECK(c->unread == 1);
  CHECK(c->why[static_cast<std::size_t>(FaultKind::NoOodle)] == 1);
  invented::Game none;
  none.put("/chr/other", Bytes(4));
  CHECK(count_models(none.open(), 200).error().kind == FaultKind::NotFound);
}
