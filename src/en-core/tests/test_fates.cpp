// What became of each line somebody had a mind to say (fates.hpp; PAGES §4.6.8): one row from the choice to its end,
// the same refusal counted on its row, and the refusals that are no rule's left out. All data is invented.
#include <doctest.h>

#include <string>

#include "en/core/fates.hpp"

using namespace en;
using namespace en::core;
using Result = proto::LineFate::Result;
using Source = proto::LineFate::Source;

namespace {

BarkNote note(BarkNote::What what, std::uint32_t id, std::uint64_t speaker, bool seed = true, std::string why = {}) {
  BarkNote n;
  n.what = what;
  n.id = id;
  n.trigger = "struck_hard";
  n.speaker = proto::ChrHandle{speaker};
  n.who = augur::ActorRef::mute(n.speaker);
  n.on_screen = true;
  n.seed = seed;
  n.why = std::move(why);
  n.text = "Never shown on the page.";
  return n;
}

Refused refusal(std::string why, std::uint64_t speaker, Mono at, PlayMs until = 0) {
  return Refused{"greet_player", proto::ChrHandle{speaker}, augur::ActorRef::mute(proto::ChrHandle{speaker}),
                 std::move(why), until, at, true};
}

const Directory kCast;

FateAt when(PlayMs play) { return FateAt{2, play, &kCast, {}}; }

}  // namespace

TEST_CASE("fates: a line's row from its choice to its end") {
  FateLog log;
  log.note(note(BarkNote::What::Admitted, 7, 1), false, when(1000));
  log.note(note(BarkNote::What::Admitted, 8, 2), false, when(1100));
  REQUIRE(log.view().size() == 2);
  CHECK(log.view()[0].result == Result::Waiting);
  log.note(note(BarkNote::What::Shown, 7, 1, false), false, when(1500));
  log.note(note(BarkNote::What::Dropped, 8, 2, true, "offscreen"), false, when(1600));
  auto v = log.view();
  REQUIRE(v.size() == 2);
  CHECK(v[0].result == Result::Dropped);  // newest first
  CHECK(v[0].why == "offscreen");
  CHECK(v[1].result == Result::Played);
  CHECK(v[1].source == Source::Prepared);  // a reaction's line that is no seed comes from the pools
  CHECK(v[1].journey == 2);
  CHECK(v[1].t_play_ms == 1500);
  // Taken down after it showed: it still played.
  log.note(note(BarkNote::What::Dropped, 7, 1, false, "interrupted"), false, when(1700));
  CHECK(log.view()[1].result == Result::Played);
}

TEST_CASE("fates: an own line has no number until it is ready, and its model's words read as live") {
  FateLog log;
  log.note(note(BarkNote::What::Admitted, 0, 5), true, when(0));
  log.note(note(BarkNote::What::Shown, 0x4000'0001u, 5, false), true, when(3000));
  REQUIRE(log.view().size() == 1);
  CHECK(log.view()[0].result == Result::Played);
  CHECK(log.view()[0].source == Source::Live);
  CHECK(log.view()[0].own);
  log.note(note(BarkNote::What::Admitted, 0, 5), true, when(9000));
  log.note(note(BarkNote::What::Shown, 0x4000'0002u, 5, true), true, when(9500));
  CHECK(log.view()[0].source == Source::Written);  // the seed spoke for a failed call
}

TEST_CASE("fates: nobody off screen is told of, save by a line that showed (SP7)") {
  FateLog log;
  Refused hidden = refusal("pace:gap", 1, 1000);
  hidden.on_screen = false;
  log.refused(hidden, false, when(1000));
  CHECK(log.view().empty());
  for (const bool shows : {false, true}) {
    CAPTURE(shows);
    BarkNote n = note(BarkNote::What::Admitted, shows ? 8 : 7, 2);
    n.on_screen = false;
    log.note(n, false, when(2000));
    CHECK(log.view().empty());
    log.note(note(shows ? BarkNote::What::Shown : BarkNote::What::Dropped, n.id, 2, true, shows ? "" : "offscreen"),
             false, when(2500));
    CHECK(log.view().size() == (shows ? 1 : 0));
  }
}

TEST_CASE("fates: a refusal counts on its row while it stands, and no rule's refusals are left out") {
  FateLog log;
  for (int i = 0; i < 5; ++i) log.refused(refusal("pace:gap", 1, 1000 * i, 6000), true, when(1000 * i));
  REQUIRE(log.view().size() == 1);
  CHECK(log.view()[0].times == 5);
  CHECK(log.view()[0].t_play_ms == 4000);
  CHECK(log.view()[0].until_play_ms == 6000);
  for (Mono t = 4100; t < 4500; t += 100) log.refused(refusal("pace:gap", 1, t, 6000), true, when(t));
  REQUIRE(log.view().size() == 1);
  CHECK(log.view()[0].times == 5);  // the fifth one, still standing at the steps after it
  CHECK(log.view()[0].t_play_ms == 4400);
  log.refused(refusal("gate:conversation", 1, 4000), true, when(4000));  // another rule: another row
  log.refused(refusal("pace:gap", 2, 4000), true, when(4000));           // another speaker
  log.refused(refusal("pace:gap", 1, 4400 + kFateAgainMs), true, when(20'000));  // and after a while
  CHECK(log.view().size() == 4);
  for (const char* why : {"gate:inactive", "gate:epoch", "gate:speaker", "gate:voice"}) {
    log.refused(refusal(why, 9, 50'000), false, when(50'000));
  }
  CHECK(log.view().size() == 4);
  for (std::uint64_t i = 0; i < 2 * kFatesKept; ++i) log.refused(refusal("late", 100 + i, 60'000), false, when(60'000));
  CHECK(log.view().size() == kFatesKept);
  log.clear();
  CHECK(log.view().empty());
}
