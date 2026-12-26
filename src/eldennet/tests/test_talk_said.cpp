// Whether the game says what the reader's run named (talk_said.hpp): the first line's place among the named, how many
// come in their order, what an answer of the player's begins anew, and what is told of no talk. Every number invented.
#include <doctest.h>

#include <vector>

#include "en/shell/talk_said.hpp"

using namespace en;
using namespace en::shell;
using Note = TalkSaid::Note;

namespace {

core::TalkWant wants(std::uint32_t talk = 1, std::vector<std::int64_t> chosen = {}, std::uint64_t body = 0x500) {
  return {proto::ChrHandle{body}, talk, std::move(chosen)};
}

std::vector<core::GameLine> rows(std::vector<std::uint32_t> ids) {
  std::vector<core::GameLine> out;
  for (const std::uint32_t id : ids) out.push_back({id, "The ford is drowned."});
  return out;
}

Note only(TalkSaid& t) {
  const std::vector<Note> all = t.notes();
  REQUIRE(all.size() == 1);
  return all.front();
}

}  // namespace

TEST_CASE("what the game said: all of it as it was named") {
  TalkSaid t;
  t.want(wants(), 1'000);
  t.line(0, 1'000);
  t.named(rows({31, 32, 33}), 1'400);
  t.line(31, 2'000);
  t.line(31, 2'100);  // still that one
  t.line(32, 4'000);
  t.line(0, 6'000);
  t.line(33, 6'100);
  CHECK(t.notes().empty());  // the stretch isn't over
  t.want(std::nullopt, 9'000);
  const Note n = only(t);
  CHECK(n.named == 3);
  CHECK(n.said == 3);
  CHECK(n.first == 1);
  CHECK(n.in_order == 3);
  CHECK(n.known_ms == 400);
  CHECK(n.first_ms == 1'000);
}

TEST_CASE("what the game said: another of the named first, one that nobody named, and a run that came late or never") {
  TalkSaid t;
  t.want(wants(), 0);
  t.line(32, 50);  // said before the run is known: held against it all the same
  t.named(rows({31, 32}), 900);
  t.want(wants(2), 3'000);
  Note n = only(t);
  CHECK(n.first == 2);
  CHECK(n.in_order == 0);
  CHECK(n.first_ms == 50);
  CHECK(n.known_ms == 900);

  t.named(rows({31, 32}), 3'050);
  t.named(rows({41, 42}), 3'100);  // a flag changed, and another run holds
  t.line(41, 3'200);
  t.line(77, 4'200);
  t.want(wants(3), 5'000);
  n = only(t);
  CHECK(n.first == 1);
  CHECK(n.said == 2);
  CHECK(n.in_order == 1);

  t.line(77, 5'050);  // left standing by the talk before
  t.line(88, 5'100);
  t.want(std::nullopt, 6'000);
  n = only(t);
  CHECK(n.named == 0);
  CHECK(n.said == 1);
  CHECK(n.first == 0);
  CHECK(n.known_ms == 0);
}

TEST_CASE("what the game said: an answer of the player's begins a stretch of its own") {
  TalkSaid t;
  t.want(wants(), 0);
  t.named(rows({31}), 10);
  t.line(31, 100);
  t.want(wants(1, {1}), 2'000);
  CHECK(only(t).in_order == 1);
  t.named(rows({35, 36}), 2'010);
  t.line(31, 2'020);  // the old one, not yet gone
  t.line(35, 2'500);
  t.want(std::nullopt, 4'000);
  const Note n = only(t);
  CHECK(n.said == 1);
  CHECK(n.first == 1);
  CHECK(n.first_ms == 500);
}

TEST_CASE("what the game said: nothing said is nothing told, whoever stands there") {
  TalkSaid t;
  t.line(31, 0);  // nobody was asked about
  t.want(wants(), 100);
  t.named(rows({31}), 200);
  t.want(wants(1, {}, 0x600), 300);
  t.want(std::nullopt, 400);
  CHECK(t.notes().empty());
  t.want(wants(), 500);
  for (std::uint32_t i = 1; i <= 100; ++i) t.line(i, 500 + i);  // no talk has so many: they are counted up to a bound
  t.want(std::nullopt, 900);
  CHECK(only(t).said == 64);
}
