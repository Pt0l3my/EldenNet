// The game's own talk, opened by one tap of its talk key (talk_open.hpp): when it is pressed, and above all when not.
#include <doctest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <utility>

#include "en/shell/talk_open.hpp"

using namespace en;
using namespace en::shell;

namespace {

constexpr std::uint32_t kTalk = 7;
constexpr proto::ChrHandle kWho{0x500}, kOther{0x600};

// A world with an offer, seen once already; GraceUI answers as `says`, and the tap's end comes with the next step.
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
    (void)step();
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
      [](World& w) { w.offer(kTalk, kOther); },    // somebody else is nearer
      [](World& w) { w.ui.offer_shown = false; },  // it stands ready, and isn't on the screen
      [](World& w) { w.ui.offer_shown.reset(); },  // nobody read whether it is
      [](World& w) { w.no_offer(); },
      [](World& w) { w.ui.offer_at_hand.reset(); },
      [](World& w) { w.ui.offer_talk.reset(); },                  // a build that names no number of a talk's
      [](World& w) { w.ui.talk_list = proto::Ui::Lines{3, 0}; },  // one that was up before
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
  World w;
  w.offer(kTalk + 1, kWho);  // an item at their feet, a door, a grace
  CHECK(w.run(3'000) == OpenEnd::OtherAct);
  CHECK(w.taps == 0);
}

TEST_CASE("talk open: never on an old look, nor while the player's keys reach the game") {
  World w;
  CHECK_FALSE(w.step(250, kOpenFreshMs + 1));
  CHECK(w.taps == 0);
  w.ours = false;
  CHECK_FALSE(w.step());
  CHECK(w.taps == 0);
  w.ours = true;
  CHECK_FALSE(w.step(50, kOpenFreshMs));
  CHECK(w.taps == 1);
}

TEST_CASE("talk open: never on one look alone, for the offer can go within a tenth of a second") {
  World w;
  CHECK(w.taps == 0);  // the first look had it
  w.no_offer();
  CHECK_FALSE(w.step(100));
  w.offer(kTalk, kWho);
  CHECK_FALSE(w.step(100));  // here again, for the first time
  CHECK_FALSE(w.step(40, 40));  // the same look once more
  CHECK(w.taps == 0);
  CHECK_FALSE(w.step(60));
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

TEST_CASE("talk open: a call of theirs while the offer is away for a moment is no talk, and the key is pressed after it") {
  World w;
  w.ui.talk_speaker = kWho;
  w.no_offer();
  CHECK_FALSE(w.step());
  CHECK_FALSE(w.step(100));
  w.offer(kTalk, kWho);
  CHECK_FALSE(w.step());
  CHECK(w.taps == 0);
  CHECK_FALSE(w.step());
  CHECK(w.taps == 1);

  World own;  // one that runs by itself is found all the same, and no key is pressed
  own.ui.talk_speaker = kWho;
  own.no_offer();
  CHECK_FALSE(own.run(kOpenGoneMs));
  CHECK(own.step() == OpenEnd::Opened);
  CHECK(own.taps == 0);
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
  CHECK(told(OpenEnd::OtherAct) == core::TalkEnd::OtherAct);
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

TEST_CASE("talk open: whatever the game and GraceUI do, one press at the most, on that offer alone, and an end in time") {
  std::mt19937 rng{20270101};
  const auto one_in = [&](std::uint32_t n) { return rng() % n == 0; };
  std::uint32_t pressed = 0, opened = 0;
  for (int round = 0; round < 20'000; ++round) {
    TalkOpen open;
    proto::Ui ui;
    std::uint64_t now = 1'000;
    bool ours = !one_in(8), stands = true;
    std::uint32_t taken = 0;
    std::uint64_t over_at = 0;  // the tap's end; 0: none under way
    Tapped next = Tapped::Nothing;
    std::optional<OpenEnd> end;
    std::uint64_t looked = 0;
    std::uint32_t in_a_row = 0;  // looks with the offer
    open.want(kWho, now);
    for (int i = 0; i < 400 && !end; ++i) {
      now += 16 + rng() % 60;
      if (one_in(6)) {
        const bool any = !one_in(3);
        ui.offer_kind = any ? std::optional(one_in(4) ? kTalk + 1 : kTalk) : std::nullopt;
        ui.offer_talk = any && !one_in(20) ? std::optional(ui.offer_kind == kTalk) : std::nullopt;
        ui.offer_shown = one_in(20) ? std::nullopt : std::optional(any);
        ui.offer_at_hand = any ? std::optional(one_in(5) ? kOther : kWho) : std::nullopt;
      }
      if (one_in(15)) ui.talk_speaker = one_in(2) ? std::optional(one_in(4) ? kOther : kWho) : std::nullopt;
      if (one_in(40)) {
        ui.talk_list = one_in(2) ? std::optional(proto::Ui::Lines{3, 0}) : std::nullopt;
        ui.talk_window_number += ui.talk_list ? 1 : 0;
      }
      if (one_in(30)) ours = !ours;
      if (one_in(200)) stands = false;
      if (over_at != 0 && now >= over_at) {
        next = one_in(10) ? Tapped::Unread : one_in(10) ? Tapped::Player : Tapped::Given;
        over_at = 0;
      }
      TalkOpen::In in{now, &ui, now - rng() % 300, ours, stands, std::exchange(next, Tapped::Nothing)};
      const bool offers = ui.offer_talk == true && ui.offer_shown == true && ui.offer_at_hand == kWho && !ui.talk_list;
      in_a_row = !offers ? 0 : in_a_row + (in.at > looked ? 1 : 0);
      looked = std::max(looked, in.at);
      TalkOpen::Out out = open.step(in);
      if (out.tap) {
        CHECK_FALSE(out.end);
        REQUIRE(in_a_row >= 2);
        REQUIRE(ui.offer_talk == true);
        REQUIRE(ui.offer_shown == true);
        REQUIRE(ui.offer_at_hand == kWho);
        REQUIRE_FALSE(ui.talk_list.has_value());
        REQUIRE(ours);
        REQUIRE(stands);
        REQUIRE(now - in.at <= kOpenFreshMs);
        REQUIRE(taken == 0);
        const Tapped says = one_in(4) ? Tapped::Later : one_in(12) ? Tapped::Refused : Tapped::Taken;
        if (says == Tapped::Later) {
          next = says;
        } else {
          taken += says == Tapped::Taken ? 1 : 0;
          if (says == Tapped::Taken && !one_in(20)) over_at = now + 50 + rng() % 150;
          in.tapped = says;
          out = open.step(in);
          REQUIRE_FALSE(out.tap);
        }
      }
      end = out.end;
    }
    REQUIRE(end);
    REQUIRE(now <= 1'000 + kOpenAskMs + kOpenEndMs + kOpenHeardMs + 3 * 76);
    REQUIRE_FALSE(open.busy());
    pressed += taken;
    opened += end == OpenEnd::Opened ? 1 : 0;
  }
  CHECK(pressed > 5'000);  // it came so far often enough for the rules to have been tried
  CHECK(opened > 1'000);
}
