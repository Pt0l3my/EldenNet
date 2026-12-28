// The game's own talk in the person's own words, through the whole core (O267; proposal 0018; taken_lines.hpp): what the
// reader is asked, the call and what the files must leave out of it, the page and its lines hidden, what is told and
// kept, and that nothing at all happens while the setting is off, a danger is near or the world is loading. The shipped
// test persona; every line is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/calls.hpp"
#include "en/core/core.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr proto::ChrHandle kKeeper{0x500};
const std::vector<GameLine> kLines = {{41, "The ford at Harrow is drowned."}, {42, "Take the reeds, and go by day."}};
const std::string kOwn = "Harrow's ford lies drowned. Go through the reeds, by day.";

struct Road {
  Core core;
  Mono t = 0;
  CallRecord calls;
  Outputs last;
  std::vector<proto::LlmRequest> requests;  // the game's talk's alone
  std::vector<proto::RequestId> cancels;
  std::vector<std::uint32_t> told;
  std::vector<std::string> pages, said;
  bool offer = true;
  std::uint32_t line = 0;

  // `hides`: somebody hides the game's lines, all that the core names, and tells it so.
  explicit Road(TakenWay way, bool yes = true, bool hides = true) : hides_(hides) {
    REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
    Behaviour b;
    b.game_talk = way;
    b.features.game_talks = yes;
    core.set_behaviour(b);
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
    if (hides_) (void)feed(CoreInput{HushNow{{5'000, 1'000}, {}}});
    offer = false;
    look(6'000);  // past the gate's hold, with nobody to talk to yet
    offer = true;
  }
  const Outputs& feed(CoreInput input) {
    last = core.step(std::move(input), t);
    for (const auto& r : last.requests) {
      if (r.id >= kTakenRequests) requests.push_back(r);
    }
    for (const auto id : last.cancels) cancels.push_back(id);
    for (const CallNote& n : last.calls) calls.note(n, static_cast<std::uint64_t>(t));
    for (const augur::Event& e : last.events) {
      const auto* s = std::get_if<augur::NpcSaid>(&e.kind);
      if (s != nullptr && s->text && s->motive == augur::Motive::StageTalk) said.push_back(*s->text);
    }
    told.insert(told.end(), last.told_lines.begin(), last.told_lines.end());
    return last;
  }
  void look(Mono ms) {
    for (const Mono until = t + ms; t < until;) {
      t += 100;
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::Chr c;
      c.handle = kKeeper;
      c.param = 81100;
      c.dist_m = 2.0f;
      c.bearing_deg = 3.0f;
      c.hp = proto::Meter{100, 100};
      (void)s.chars.try_push_back(c);
      if (offer) {
        s.ui.offer_at_hand = kKeeper;
        s.ui.offer_shown = true;
        s.ui.offer_kind = 1;
      }
      if (line != 0) {
        s.ui.talk_speaker = kKeeper;
        s.ui.talk_line = line;
      }
      const Outputs o = feed(in(s));
      std::vector<std::uint32_t> held;
      for (const Hush& h : o.hide_lines) held.push_back(h.line);
      if (hides_ && held != held_) {
        held_ = held;
        (void)feed(CoreInput{HushNow{{5'000, 1'000}, std::move(held)}});
        last.hide_lines = o.hide_lines;
        last.talk_want = o.talk_want;
      }
      if (o.ui.page && (pages.empty() || pages.back() != o.ui.page->text)) {
        pages.push_back(o.ui.page->text);
        (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, static_cast<std::uint64_t>(t)}}});
        last.hide_lines = o.hide_lines;
      }
    }
  }
  void known() {
    REQUIRE(last.talk_want);
    CoreInput::GameLines g{last.talk_want->body, kLines};
    g.talk = last.talk_want->talk;
    g.choices = static_cast<std::uint32_t>(last.talk_want->chosen.size());
    g.ends = true;
    (void)feed(CoreInput{std::move(g)});
  }
  void answer(const std::string& text) {
    proto::LlmEvent d;
    d.id = requests.back().id;
    d.text = text;
    (void)feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = requests.back().id;
    e.chat = proto::ChatResult{};
    (void)feed(CoreInput{e});
  }

 private:
  bool hides_;
  std::vector<std::uint32_t> held_;
};

}  // namespace

TEST_CASE("the game's own talk through the core: asked for, made, shown in its place, told and kept") {
  Road r(TakenWay::Over);
  CHECK_FALSE(r.last.talk_want);
  r.look(200);
  REQUIRE(r.last.talk_want);
  CHECK(r.last.talk_want->body == kKeeper);
  CHECK(r.requests.empty());
  r.known();
  r.look(100);
  REQUIRE(r.requests.size() == 1);
  // The passage goes to the model, and its words are named to the files as what they must leave out.
  const auto& chat = std::get<proto::ChatRequest>(r.requests[0].body);
  const std::string task = chat.messages.back().joined();
  CHECK(task.find("The ford at Harrow is drowned. Take the reeds, and go by day.") != std::string::npos);
  CHECK(r.calls.game_words(r.requests[0].id) == task);
  r.answer(kOwn);
  r.look(200);
  CHECK(r.last.hide_lines == std::vector<Hush>{{41, 1'000}, {42, 5'000}});
  CHECK(r.pages.empty());
  r.offer = false;
  r.line = 41;
  r.look(1'000);
  r.line = 42;
  r.look(1'000);
  REQUIRE_FALSE(r.pages.empty());
  CHECK(kOwn.rfind(r.pages.front(), 0) == 0);
  r.line = 0;
  r.look(12'000);
  CHECK(r.told == std::vector<std::uint32_t>{41, 42});
  CHECK(r.last.hide_lines.empty());
  CHECK(r.said == std::vector<std::string>{kOwn});  // as anything they say: heard, and remembered
}

TEST_CASE("the game's own talk through the core: off, nothing is asked of anyone; dry, nothing is shown or hidden") {
  SUBCASE("off, or without the player's yes") {
    for (const TakenWay way : {TakenWay::Off, TakenWay::Dry, TakenWay::After, TakenWay::Over}) {
      CAPTURE(static_cast<int>(way));
      Road r(way, way == TakenWay::Off);
      r.look(2'000);
      CHECK_FALSE(r.last.talk_want);
      r.offer = false;
      r.line = 41;
      r.look(2'000);
      CHECK_FALSE(r.last.talk_want);
      CHECK(r.requests.empty());
      CHECK(r.last.taken.empty());
    }
  }
  SUBCASE("dry") {
    Road r(TakenWay::Dry);
    r.look(200);
    r.known();
    r.look(100);
    REQUIRE(r.requests.size() == 1);
    r.answer(kOwn);
    r.offer = false;
    r.line = 41;
    r.look(2'000);
    CHECK(r.last.hide_lines.empty());
    CHECK(r.pages.empty());
    r.line = 0;
    r.look(8'000);
    CHECK(r.told.empty());
  }
}

TEST_CASE("the game's own talk through the core: nobody hides its lines, and nothing is asked for or shown") {
  Road r(TakenWay::Over, true, false);
  r.look(2'000);
  CHECK_FALSE(r.last.talk_want);
  r.offer = false;
  r.line = 41;
  r.look(3'000);
  CHECK(r.requests.empty());
  CHECK(r.pages.empty());
  CHECK(r.last.hide_lines.empty());
}

TEST_CASE("the game's own talk through the core: a load lets go of the call, the lines and the talk") {
  Road r(TakenWay::Over);
  r.look(200);
  r.known();
  r.look(100);
  REQUIRE(r.requests.size() == 1);
  r.t += 100;
  (void)r.feed(in(loading(r.t)));
  CHECK_FALSE(r.last.talk_want);
  CHECK(r.last.hide_lines.empty());
  r.t += 100;
  (void)r.feed(in(loading(r.t)));
  CHECK(std::find(r.cancels.begin(), r.cancels.end(), r.requests[0].id) != r.cancels.end());
  r.answer(kOwn);  // too late
  CHECK(r.last.hide_lines.empty());
}
