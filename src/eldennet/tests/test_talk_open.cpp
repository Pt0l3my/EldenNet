// The game's own talk, opened by one tap of its talk key (talk_open.hpp): when it is pressed, and above all when not.
#include <doctest.h>

#include <cstdint>
#include <functional>
#include <optional>

#include "en/shell/talk_open.hpp"

using namespace en;
using namespace en::shell;

namespace {

constexpr std::uint32_t kTalk = 7;
constexpr proto::ChrHandle kWho{0x500}, kOther{0x600};

// A world with an offer, looked at now; GraceUI answers as `says`, and the tap's end comes with the next step.
struct World {
  proto::Ui ui;
  TalkOpen open;
  std::uint64_t now = 10'000;
  bool ours = true, stands = true;
  Tapped says = Tapped::Taken, ends = Tapped::Given;
  std::uint32_t taps = 0;
  bool under_way = false;

  World() {
    offer(kTalk, kWho);
    ui.talk_window_number = 4;
    open.want(kWho, now);
  }
  void offer(std::uint32_t kind, proto::ChrHandle who) {
    ui.offer_kind = kind;
    ui.offer_talk = kind == kTalk;
    ui.offer_shown = true;
    ui.offer_at_hand = who;
  }
  void no_offer() {
    ui.offer_kind.reset();
    ui.offer_talk.reset();
    ui.offer_shown = false;
    ui.offer_at_hand.reset();
  }
  std::optional<OpenEnd> step(std::uint64_t ms = 50, std::uint64_t old = 0) {
    now += ms;
    TalkOpen::In in{now, &ui, now - old, ours, stands, Tapped::Nothing};
    if (under_way) in.tapped = ends;
    under_way = false;
    TalkOpen::Out out = open.step(in);
    if (out.tap) {
      ++taps;
      in.tapped = says;
      under_way = says == Tapped::Taken;
      out = open.step(in);
      CHECK_FALSE(out.tap);
    }
    return out.end;
  }
  std::optional<OpenEnd> run(std::uint64_t ms) {
    for (std::uint64_t i = 0; i < ms; i += 50) {
      if (const auto e = step()) return e;
    }
    return std::nullopt;
  }
};

}  // namespace

TEST_CASE("talk open: one tap where the game offers the talk, and it is open once they speak or a list comes") {
  for (const bool list : {false, true}) {
    World w;
    CHECK_FALSE(w.step());
    CHECK_FALSE(w.step());
    CHECK(w.taps == 1);
    w.no_offer();
    CHECK_FALSE(w.run(300));
    if (list) {
      w.ui.talk_list = proto::Ui::Lines{4, 0};
      ++w.ui.talk_window_number;
    } else {
      w.ui.talk_speaker = kWho;
    }
    CHECK(w.step() == OpenEnd::Opened);
    CHECK(w.taps == 1);
    CHECK_FALSE(w.open.busy());
  }
}

TEST_CASE("talk open: never with another offer, another person, or while a window is up") {
  const std::function<void(World&)> wrong[] = {
      [](World& w) { w.offer(kTalk + 1, kWho); },                        // an item at their feet, a door, a grace
      [](World& w) { w.offer(kTalk, kOther); },                          // somebody else is nearer
      [](World& w) { w.ui.offer_shown = false; },                        // it stands ready, and isn't on the screen
      [](World& w) { w.ui.offer_shown.reset(); },                        // nobody read whether it is
      [](World& w) { w.no_offer(); },
      [](World& w) { w.ui.offer_at_hand.reset(); },
      [](World& w) { w.ui.offer_talk.reset(); },                         // a build that names no number of a talk's
      [](World& w) { w.ui.talk_list = proto::Ui::Lines{3, 0}; },         // one that was up before
      [](World& w) { w.ui.talk_question = proto::Ui::Lines{2, 1}; },
      [](World& w) { w.ui.talk_window = true; },
  };
  for (const auto& make : wrong) {
    World w;
    make(w);
    const auto end = w.run(3'000);
    CHECK(end == OpenEnd::NotOffered);
    CHECK(w.taps == 0);
  }
}

TEST_CASE("talk open: never on an old look, nor while the player's keys reach the game") {
  World w;
  CHECK_FALSE(w.step(50, kOpenFreshMs + 1));
  CHECK(w.taps == 0);
  w.ours = false;
  CHECK_FALSE(w.step());
  CHECK(w.taps == 0);
  w.ours = true;
  CHECK_FALSE(w.step(50, kOpenFreshMs));
  CHECK(w.taps == 1);
}

TEST_CASE("talk open: what they call out by themselves is no talk, and no hindrance") {
  World w;
  w.ui.talk_speaker = kWho;  // with the offer up all through it
  CHECK_FALSE(w.step());
  CHECK(w.taps == 1);
  CHECK_FALSE(w.run(500));
  w.no_offer();
  CHECK(w.step() == OpenEnd::Opened);
}

TEST_CASE("talk open: once, whatever becomes of it") {
  World w;  // the game did nothing with it
  CHECK_FALSE(w.step());
  CHECK(w.run(5'000) == OpenEnd::Unheard);
  CHECK(w.taps == 1);
  CHECK_FALSE(w.run(1'000));
  CHECK(w.taps == 1);

  for (const auto& [ends, end] : {std::pair{Tapped::Unread, OpenEnd::Unheard}, {Tapped::Player, OpenEnd::Player}}) {
    World v;
    v.ends = ends;
    CHECK_FALSE(v.step());
    CHECK(v.step() == end);
    CHECK(v.taps == 1);
  }
  World lost;  // its end is never told
  lost.ends = Tapped::Nothing;
  CHECK_FALSE(lost.step());
  CHECK(lost.run(3'000) == OpenEnd::Unheard);
  CHECK(lost.taps == 1);
}

TEST_CASE("talk open: GraceUI's answers, and a screen of ours that went") {
  World later;
  later.says = Tapped::Later;
  CHECK_FALSE(later.step());
  CHECK_FALSE(later.step());
  CHECK(later.taps == 2);
  later.says = Tapped::Taken;
  CHECK_FALSE(later.step());
  CHECK(later.taps == 3);

  World put_off;  // for good: the offer stands, and no tap is taken
  put_off.says = Tapped::Later;
  CHECK(put_off.run(3'000) == OpenEnd::Refused);

  World refused;
  refused.says = Tapped::Refused;
  CHECK(refused.step() == OpenEnd::Refused);

  World closed;
  closed.stands = false;
  CHECK(closed.step() == OpenEnd::Player);
  CHECK(closed.taps == 0);

  // Once it is pressed, our own screen may go: the talk begins all the same.
  World pressed;
  CHECK_FALSE(pressed.step());
  CHECK_FALSE(pressed.step());
  pressed.stands = pressed.ours = false;
  CHECK_FALSE(pressed.step());
  pressed.no_offer();
  pressed.ui.talk_speaker = kWho;
  CHECK(pressed.step() == OpenEnd::Opened);
}

TEST_CASE("talk open: what the core is told of its end") {
  CHECK(told(OpenEnd::Opened) == core::TalkEnd::Opened);
  CHECK(told(OpenEnd::NotOffered) == core::TalkEnd::NotOffered);
  for (const OpenEnd e : {OpenEnd::Refused, OpenEnd::Player, OpenEnd::Unheard}) CHECK(told(e) == core::TalkEnd::ByHand);
}

TEST_CASE("talk open: nothing without a wish, and nothing after it was given up") {
  World w;
  w.open.stop();
  CHECK_FALSE(w.run(1'000));
  CHECK(w.taps == 0);
  TalkOpen none;
  CHECK_FALSE(none.step({}).tap);
  // No look at all: the time alone ends it.
  none.want(kWho, 0);
  CHECK_FALSE(none.step({.now = kOpenAskMs, .ours = true, .stands = true}).end);
  CHECK(none.step({.now = kOpenAskMs + 1, .ours = true, .stands = true}).end == OpenEnd::NotOffered);
}
