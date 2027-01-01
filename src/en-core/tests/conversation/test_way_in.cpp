// The way into a page of the game's own from ours (way_in.hpp; O286's note of 2027-01-01; proposal 0024 §10): "Buy" and
// "Sell" open the game's talk with the person, once, and have the entry chosen in their list; what stops it, and what
// is said then. By the rules alone, and through the whole core. Every name and word is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/answer_meant.hpp"
#include "en/core/core.hpp"
#include "en/core/way_in.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr proto::ChrHandle kKeeper{0x500}, kOther{0x600};
using What = WayNote::What;

struct Way {
  WayIn way;
  Mono now = 1'000;
  bool may = true, offered = true, native = false;
  proto::ChrHandle with;
  std::vector<proto::ChrHandle> opened;
  std::vector<What> notes;
  std::string notice;

  void want(std::int64_t entry = 6) { way.want(WayIn::Wish{kKeeper, entry, "Lamp keeper", "Sell lamps"}, now); }
  void step(Mono ms = 33) {
    now += ms;
    WayIn::Out out = way.step({now, may, offered, native, with});
    if (out.open) opened.push_back(out.open->body);
    for (const WayNote& n : out.notes) notes.push_back(n.what);
    if (out.notice) notice = *out.notice;
  }
  void talk(proto::ChrHandle who = kKeeper) {
    native = true;
    with = who;
  }
};

}  // namespace

TEST_CASE("the way in: the talk is opened once, and the entry is held out to their list and nobody else's") {
  Way w;
  w.step();
  CHECK(w.opened.empty());
  w.want();
  CHECK_FALSE(w.way.entry(kKeeper));  // nothing was pressed yet
  w.step();
  CHECK(w.opened == std::vector<proto::ChrHandle>{kKeeper});
  CHECK(w.way.entry(kKeeper) == 6);
  CHECK_FALSE(w.way.entry(kOther));
  w.step();
  w.want(9);  // the button once more, or another: the one on its way stays
  w.step();
  CHECK(w.opened.size() == 1);
  CHECK(w.way.entry(kKeeper) == 6);
  w.way.opened(kOther, TalkEnd::ByHand);  // not this one's
  w.talk();
  w.way.opened(kKeeper, TalkEnd::Opened);
  w.step(1'000);
  // They may greet the player for as long as they like before the list comes.
  for (int i = 0; i < 40; ++i) w.step(1'000);
  CHECK(w.way.entry(kKeeper) == 6);
  w.way.met(true, w.now);
  w.step();
  CHECK_FALSE(w.way.body());
  CHECK(w.notes == std::vector<What>{What::Asked, What::Opened, What::Chosen});
  CHECK(w.notice.empty());
}

TEST_CASE("the way in: what stops it, and what the player is told") {
  SUBCASE("the game doesn't offer the talk from here") {
    Way w;
    w.offered = false;
    w.want();
    w.step();
    CHECK(w.opened.empty());
    CHECK(w.notes == std::vector<What>{What::Far});
    CHECK(w.notice == "Step closer to Lamp keeper: the game doesn't offer the talk from here.");
  }
  SUBCASE("the shell sees that it doesn't") {
    Way w;
    w.want();
    w.step();
    w.way.opened(kKeeper, TalkEnd::NotOffered);
    w.step();
    CHECK(w.notes == std::vector<What>{What::Asked, What::Far});
  }
  SUBCASE("it didn't come about, or the player's own key came first") {
    Way w;
    w.want();
    w.step();
    w.way.opened(kKeeper, TalkEnd::ByHand);
    w.step();
    CHECK(w.notes == std::vector<What>{What::Asked, What::ByHand});
    CHECK(w.notice == "Talk to Lamp keeper with the game's own key, and choose \"Sell lamps\".");
    CHECK_FALSE(w.way.entry(kKeeper));
  }
  SUBCASE("no answer comes at all: a build that presses nothing") {
    Way w;
    w.want();
    w.step();
    w.step(WayIn::kOpenMs - 100);
    CHECK(w.way.body());
    w.step(100);
    CHECK(w.notes == std::vector<What>{What::Asked, What::ByHand});
    w.want();  // and it may be asked for again
    w.step();
    CHECK(w.opened.size() == 2);
  }
  SUBCASE("a fight, or the switch turned off") {
    Way w;
    w.want();
    w.step();
    w.may = false;
    w.step();
    CHECK(w.notes == std::vector<What>{What::Asked, What::Gone});
    CHECK(w.notice.empty());
    w.may = true;
    w.way.opened(kKeeper, TalkEnd::ByHand);  // its answer comes late, and says nothing any more
    w.step();
    CHECK(w.notes.size() == 2);
  }
  SUBCASE("the talk ends, and is another's") {
    for (const bool other : {false, true}) {
      Way w;
      w.want();
      w.step();
      w.talk();
      w.step();
      if (other)
        w.with = kOther;
      else
        w.native = false;
      w.step();
      CHECK(w.notes == std::vector<What>{What::Asked, What::Gone});
      CHECK_FALSE(w.way.entry(kKeeper));
    }
  }
  SUBCASE("their list hasn't got it") {
    Way w;
    w.want();
    w.step();
    w.talk();
    w.step();
    w.way.met(false, w.now);
    w.step();
    CHECK(w.notes == std::vector<What>{What::Asked, What::NoEntry});
    CHECK(w.notice == "\"Sell lamps\" isn't on Lamp keeper's list any more.");
  }
  SUBCASE("their talk runs already: nothing is pressed, and the list is waited for") {
    Way w;
    w.talk();
    w.want();
    w.step();
    CHECK(w.opened.empty());
    CHECK(w.way.entry(kKeeper) == 6);
  }
}

TEST_CASE("an entry asked for in its own words, where nothing was asked") {
  const std::vector<std::string> list = {"Buy lamps", "Sell", "About the ford"};
  const auto is = [&](std::string_view line) { return words_meant(line, list, "Lamp keeper"); };
  CHECK(is("Sell") == 1);
  CHECK(is("I'd like to sell, please.") == 1);
  CHECK(is("Let me sell now, keeper") == 1);
  CHECK_FALSE(is("Sell?"));
  CHECK_FALSE(is("Would you sell me a lamp"));
  CHECK_FALSE(is("I sell my sword to no one"));
  CHECK_FALSE(is("2"));  // a number answers what they asked last
  CHECK_FALSE(is("the second"));
  CHECK_FALSE(is("yes"));
}

// ---- Through the whole core ----

namespace {

struct Stall {
  Core core;
  Mono t = 0;
  Outputs last;
  std::vector<proto::ChrHandle> open_talk;
  std::vector<ChosenAnswer> chosen;
  std::vector<What> way;
  std::vector<std::string> toasts;
  std::size_t calls = 0;
  bool offer = true, window = false;
  std::uint32_t line = 0;

  explicit Stall(bool on = true) {
    REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
    Behaviour b;
    b.features.game_answers = on;
    core.set_behaviour(b);
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
    look(6'000);
  }
  const Outputs& feed(CoreInput input) {
    last = core.step(std::move(input), t);
    calls += last.requests.size();
    if (last.open_talk) open_talk.push_back(last.open_talk->body);
    if (last.choose) chosen.push_back(*last.choose);
    for (const WayNote& n : last.way) way.push_back(n.what);
    for (const proto::Toast& x : last.ui.toasts) {
      if (std::find(toasts.begin(), toasts.end(), x.text) == toasts.end()) toasts.push_back(x.text);
    }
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
      s.ui.talk_window = window;
      (void)feed(in(s));
    }
  }
  const Outputs& event(proto::UiEvent e) { return feed(CoreInput{std::move(e)}); }
  // A box of ours open on the keeper, and their list read.
  void box() {
    look(1'000);
    (void)event(proto::UiEvent{proto::UiEvent::OpenChat{}});
    look(500);
    TalkRows rows;
    rows.body = kKeeper;
    rows.rows = {{4, "Buy lamps", TalkRow::Leads::Shop}, {6, "Sell", TalkRow::Leads::Other}};
    (void)feed(CoreInput{CoreInput::Rows{std::move(rows)}});
    look(200);
  }
  // The game's talk as our press opens it: a line of theirs, then the list.
  void talk_opens(bool has_it = true) {
    offer = false;
    line = 41;
    look(300);
    (void)feed(CoreInput{CoreInput::TalkOpened{kKeeper, TalkEnd::Opened}});
    look(2'000);
    line = 0;
    window = true;
    look(200);
    GameQuestion q;
    q.body = kKeeper;
    q.id = 11;
    q.list = true;
    q.answers = {{4, "Buy lamps", TalkRow::Leads::Shop, true}};
    if (has_it) q.answers.push_back({6, "Sell", TalkRow::Leads::Other, true});
    q.answers.push_back({9, "Leave", TalkRow::Leads::Leave, true});
    q.whole = true;
    (void)feed(CoreInput{CoreInput::Question{std::move(q)}});
    look(200);
  }
  [[nodiscard]] bool told(std::string_view what) const {
    return std::any_of(toasts.begin(), toasts.end(), [&](const std::string& x) { return x.find(what) != x.npos; });
  }
};

}  // namespace

TEST_CASE("the way in through the core: \"Sell\" opens the game's talk and its line is chosen, with nobody asked") {
  for (const char* said : {"Sell", "I'd like to sell."}) {
    CAPTURE(said);
    Stall r;
    r.box();
    REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
    REQUIRE(r.last.ui.person);
    CHECK(r.last.ui.person->way_in);
    const std::size_t before = r.calls;
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{said, {}, {}}});
    r.look(200);
    CHECK(r.open_talk == std::vector<proto::ChrHandle>{kKeeper});
    CHECK(r.calls == before);                            // the person says nothing to it
    CHECK(r.last.ui.chat.view == proto::BoxView::Open);  // it holds the keys until the talk is there
    r.talk_opens();
    CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6}});
    CHECK(r.calls == before);
    CHECK(r.way == std::vector<What>{What::Asked, What::Opened, What::Chosen});
    (void)r.feed(CoreInput{CoreInput::Chosen{11, ChoiceEnd::Done}});
    r.window = false;
    (void)r.feed(CoreInput{CoreInput::Question{}});
    r.look(1'000);
    CHECK(r.open_talk.size() == 1);
    CHECK(r.chosen.size() == 1);
  }
}

TEST_CASE("the way in through the core: \"Buy\" on a good leads to the entry whose goods are open") {
  Stall r;
  r.box();
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Buy lamps", {}, {}}});  // the goods, and the person's answer
  r.look(200);
  REQUIRE(r.last.ui.person);
  REQUIRE(r.last.ui.person->open == 4);
  CHECK(r.open_talk.empty());
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
  r.look(200);
  CHECK(r.open_talk == std::vector<proto::ChrHandle>{kKeeper});
  REQUIRE(r.last.ui.person);
  CHECK(r.last.ui.person->open == 4);  // stays until the talk is there
  r.talk_opens();
  CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 0, 4}});
}

TEST_CASE("the way in through the core: what stops it") {
  SUBCASE("too far off for the game's own talk") {
    Stall r;
    r.box();
    r.offer = false;
    r.look(300);
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
    r.look(200);
    CHECK(r.open_talk.empty());
    CHECK(r.told("the game doesn't offer the talk from here"));
  }
  SUBCASE("their list hasn't got it: the box stays for the player") {
    Stall r;
    r.box();
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
    r.look(200);
    r.talk_opens(false);
    CHECK(r.chosen.empty());
    CHECK(r.told("isn't on"));
    CHECK(r.last.ui.chat.offers == std::vector<std::string>{"Buy lamps", "Leave"});
  }
  SUBCASE("with the switch off, \"Sell\" is said to the person, and \"Buy\" does nothing") {
    Stall r(false);
    r.box();
    REQUIRE(r.last.ui.person);
    CHECK_FALSE(r.last.ui.person->way_in);
    const std::size_t before = r.calls;
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
    r.look(200);
    CHECK(r.calls == before);
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
    r.look(200);
    CHECK(r.calls > before);
    CHECK(r.open_talk.empty());
  }
}
