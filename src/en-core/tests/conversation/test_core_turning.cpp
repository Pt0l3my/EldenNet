// Whom the core has turned to the Tarnished (O261; turning.hpp), through the whole core: by the row of the body talked
// with, from the talk's beginning to its end, and nobody while the switch is off, the game talks or the Tarnished rides.
// The shipped test persona; every line is invented.
#include <doctest.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/core.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr proto::ChrHandle kKeeper{0x500};

// The test persona's row with this pose, or with none.
std::vector<ContentFile> with_pose(std::string_view pose) {
  std::vector<ContentFile> files = content_with_overrides();
  const std::string row = "param = 81100, form = \"default\"";
  int rows = 0;
  for (ContentFile& f : files) {
    const auto at = f.path == "identity/personas.toml" ? f.text.find(row) : std::string::npos;
    if (at == std::string::npos) continue;
    if (!pose.empty()) f.text.insert(at + row.size(), ", pose = \"" + std::string(pose) + "\"");
    ++rows;
  }
  REQUIRE(rows == 1);
  return files;
}

struct Road {
  Core core;
  Mono t = 0;
  Outputs last;
  float dist = 2;
  bool listed = true, seen = true, rides = false;
  std::uint32_t line = 0;  // of the game's own talk with the keeper

  explicit Road(std::string_view pose = "free", bool on = true) {
    REQUIRE(core.load_content(with_pose(pose), Realm::Eval).empty());
    Behaviour b;
    b.features.turns = on;
    core.set_behaviour(b);
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
    look(6'000);  // past the gate's hold
  }
  const Outputs& feed(CoreInput input) { return last = core.step(std::move(input), t); }
  std::optional<TurnOrder> look(Mono ms) {
    for (const Mono until = t + ms; t < until;) {
      t += 250;
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.player->riding = rides;
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::Chr c;
      c.handle = kKeeper;
      c.param = 81100;
      c.dist_m = dist;
      c.bearing_deg = 3.0f;
      c.on_screen = seen;
      c.hp = proto::Meter{100, 100};
      if (listed) (void)s.chars.try_push_back(c);
      if (line != 0) {
        s.ui.talk_speaker = kKeeper;
        s.ui.talk_line = line;
      }
      (void)feed(in(s));
    }
    return last.turn;
  }
  void open() {
    (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    REQUIRE(last.ui.chat.view == proto::BoxView::Open);
  }
  void close() { (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}}); }
};

const TurnOrder kFaces{kKeeper, true}, kStays{kKeeper, false};

}  // namespace

TEST_CASE("turning through the core: who stands free is turned from the first look of the talk till the Tarnished goes") {
  Road r;
  CHECK_FALSE(r.last.turn);
  r.open();
  CHECK(r.look(250) == kFaces);
  CHECK(r.look(5'000) == kFaces);
  r.close();
  CHECK(r.look(1'000) == kStays);
  CHECK(r.look(20'000) == kStays);  // near, and in view
  r.open();
  CHECK(r.look(250) == kFaces);
  r.close();
  r.seen = false;
  CHECK_FALSE(r.look(3'000));
}

TEST_CASE("turning through the core: nobody else, by the row: sitting, lying, kneeling, or not known to stand free") {
  for (const std::string_view pose : {"", "seat", "ground", "kneels", "lies"}) {
    CAPTURE(std::string(pose));
    Road r(pose);
    r.open();
    CHECK_FALSE(r.look(2'000));
  }
  Road off("free", false);
  off.open();
  CHECK_FALSE(off.look(2'000));
}

TEST_CASE("turning through the core: let go at the game's own talk, on horseback, far away, and once they are gone") {
  SUBCASE("the game's own talk") {
    Road r;
    r.open();
    REQUIRE(r.look(500) == kFaces);
    r.line = 41;
    CHECK_FALSE(r.look(500));
  }
  SUBCASE("a line of theirs after the talk, while they still stay as they were") {
    Road r;
    r.open();
    REQUIRE(r.look(500) == kFaces);
    r.close();
    REQUIRE(r.look(500) == kStays);
    r.line = 41;
    CHECK_FALSE(r.look(250));
    r.line = 0;
    CHECK_FALSE(r.look(10'000));  // nothing is taken up again by itself
  }
  SUBCASE("on horseback") {
    Road r;
    r.rides = true;
    r.open();
    CHECK_FALSE(r.look(500));
  }
  SUBCASE("far away") {
    Road r;
    r.open();
    REQUIRE(r.look(500) == kFaces);
    r.dist = 9;
    CHECK_FALSE(r.look(500));
  }
  SUBCASE("gone") {
    Road r;
    r.open();
    REQUIRE(r.look(500) == kFaces);
    r.listed = false;
    CHECK_FALSE(r.look(1'000));
  }
  SUBCASE("a loading screen") {
    Road r;
    r.open();
    REQUIRE(r.look(500) == kFaces);
    (void)r.feed(in(loading(r.t += 250)));
    CHECK_FALSE(r.last.turn);
  }
}
