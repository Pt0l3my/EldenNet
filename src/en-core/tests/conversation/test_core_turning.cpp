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
  std::uint32_t hp = 400;
  bool listed = true, rides = false;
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
  TurnOrder look(Mono ms) {
    for (const Mono until = t + ms; t < until;) {
      t += 250;
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{hp, 400};
      s.player->riding = rides;
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::Chr c;
      c.handle = kKeeper;
      c.param = 81100;
      c.dist_m = dist;
      c.bearing_deg = 3.0f;
      c.on_screen = true;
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
  // They say something: the box opens, a line of the Tarnished's goes, and the answer's first page is on the screen.
  void speaks() {
    open();
    (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the lamp yours?"}}});
    REQUIRE(last.requests.size() == 1);
    answer(last.requests.front().id, "It is, for as long as the oil lasts.");
  }
  void answer(proto::RequestId id, const std::string& words) {
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = id;
    d.text = words;
    (void)feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = id;
    e.chat = proto::ChatResult{};
    (void)feed(CoreInput{e});
    shown();
  }
  void shown() {
    REQUIRE(last.ui.page);
    REQUIRE(last.ui.page->kind == proto::PageKind::Speech);
    (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{last.ui.page->id, t}}});
  }
  void close() { (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}}); }
};

const TurnOrder kFaces{kKeeper}, kNobody{};

}  // namespace

TEST_CASE("turning through the core: who stands free is turned from their first words to the talk's end") {
  Road r;
  CHECK(r.last.turn == kNobody);
  r.open();
  CHECK(r.look(5'000) == kNobody);  // the box alone turns nobody, nor does what the Tarnished says
  (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the lamp yours?"}}});
  REQUIRE(r.last.requests.size() == 1);
  const proto::RequestId id = r.last.requests.front().id;
  CHECK(r.look(1'000) == kNobody);
  r.answer(id, "It is, for as long as the oil lasts.");
  CHECK(r.look(250) == kFaces);
  CHECK(r.look(20'000) == kFaces);  // long after the words are off
  r.close();
  CHECK(r.last.turn == kNobody);  // with the talk's end, before another look
  CHECK(r.look(1'000) == kNobody);
  r.open();
  CHECK(r.look(5'000) == kNobody);  // spoken to again, and silent yet
}

TEST_CASE("turning through the core: a talk that ends with their words on the screen: until a little after them") {
  Road r;
  r.speaks();
  REQUIRE(r.look(250) == kFaces);
  r.close();
  CHECK(r.look(1'000) == kFaces);
  CHECK(r.look(15'000) == kNobody);
}

TEST_CASE("turning through the core: nobody else, by the row: sitting, lying, kneeling, or not known to stand free") {
  for (const std::string_view pose : {"", "seat", "ground", "kneels", "lies"}) {
    CAPTURE(std::string(pose));
    Road r(pose);
    r.speaks();
    CHECK(r.look(2'000) == kNobody);
  }
  Road off("free", false);
  off.speaks();
  CHECK(off.look(2'000) == kNobody);
}

TEST_CASE("turning through the core: let go at the game's own talk, on horseback, far away, and once they are gone") {
  SUBCASE("the game's own talk") {
    Road r;
    r.speaks();
    REQUIRE(r.look(500) == kFaces);
    r.line = 41;
    CHECK(r.look(500) == kNobody);
  }
  SUBCASE("a fight, and that is told apart") {
    Road r;
    r.speaks();
    REQUIRE(r.look(500) == kFaces);
    r.hp = 250;  // health lost: the chat goes on, and they are given back at once
    CHECK(r.look(250) == TurnOrder{std::nullopt, true});
    CHECK(r.look(10'000) == kFaces);
  }
  SUBCASE("on horseback") {
    Road r;
    r.rides = true;
    r.speaks();
    CHECK(r.look(500) == kNobody);
  }
  SUBCASE("far away") {
    Road r;
    r.speaks();
    REQUIRE(r.look(500) == kFaces);
    r.dist = 9;
    CHECK(r.look(500) == kNobody);
  }
  SUBCASE("gone") {
    Road r;
    r.speaks();
    REQUIRE(r.look(500) == kFaces);
    r.listed = false;
    CHECK(r.look(1'000) == kNobody);
  }
  SUBCASE("a loading screen") {
    Road r;
    r.speaks();
    REQUIRE(r.look(500) == kFaces);
    (void)r.feed(in(loading(r.t += 250)));
    CHECK(r.last.turn == kNobody);
  }
}
