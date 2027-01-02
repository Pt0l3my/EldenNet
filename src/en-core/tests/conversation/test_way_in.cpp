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
#include "en/core/calls.hpp"
#include "en/core/core.hpp"
#include "en/core/talk_rows.hpp"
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
    CHECK(w.notes.empty());  // not by one look
    w.step(WayIn::kOfferMs);
    CHECK(w.opened.empty());
    CHECK(w.notes == std::vector<What>{What::Far});
    CHECK(w.notice == "Step closer to Lamp keeper: the game doesn't offer the talk from here.");
  }
  SUBCASE("the offer is away as the button is pressed, and back a moment later") {
    Way w;
    w.offered = false;
    w.want();
    w.step();
    w.step();
    CHECK(w.opened.empty());
    w.offered = true;
    w.step();
    CHECK(w.opened.size() == 1);
    CHECK(w.notes == std::vector<What>{What::Asked});
    CHECK(w.notice.empty());
  }
  SUBCASE("the shell sees that it doesn't") {
    Way w;
    w.want();
    w.step();
    w.way.opened(kKeeper, TalkEnd::NotOffered);
    w.step();
    CHECK(w.notes == std::vector<What>{What::Asked, What::Far});
  }
  SUBCASE("something else is offered there first") {
    Way w;
    w.want();
    w.step();
    w.way.opened(kKeeper, TalkEnd::OtherAct);
    w.step();
    CHECK(w.notes == std::vector<What>{What::Asked, What::OtherAct});
    CHECK(w.notice ==
          "The game offers something else here first, such as a thing to pick up. Then ask Lamp keeper again.");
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
  bool sells = false;  // "Sell" leads to the player's own goods, and not to some page of the game's
  float far_m = 2.0f;  // from the Tarnished
  float bearing = 3.0f;
  std::uint32_t hp = 400;         // of the Tarnished's; less than a moment ago is a fight
  std::uint32_t runes = 1'000;
  std::vector<BuyGood> buys;
  std::vector<BuyNote> bought;
  std::vector<std::string> kept;  // of the Tarnished's lines, as the journey has them

  explicit Stall(bool on = true, const char* build = "", bool buy_here = false) {
    REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
    Behaviour b;
    b.features.game_answers = on;
    b.features.buy_here = buy_here;
    core.set_behaviour(b);
    if (*build != '\0') core.set_game_build(build);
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
    if (last.buy) buys.push_back(*last.buy);
    bought.insert(bought.end(), last.bought.begin(), last.bought.end());
    for (const Commit& c : last.commits) {
      if (c.kind == Commit::Kind::PlayerSaid) kept.push_back(c.text);
    }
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
      s.player->hp = proto::Meter{hp, 400};
      s.player->runes_held = runes;
      // A list of the game's hides the HUD (round 36: 0 under a list, 3 in play).
      s.ui.hud = window ? proto::HudState::HideAll : proto::HudState::Default;
      s.ui.subtitles_on = true;
      proto::Chr c;
      c.handle = kKeeper;
      c.param = 81100;
      c.dist_m = far_m;
      c.bearing_deg = bearing;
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
    beside();
  }
  // Their list read, whether a box is open or not.
  void beside() {
    look(500);
    TalkRows rows;
    rows.body = kKeeper;
    rows.rows = {{4, "Buy lamps", TalkRow::Leads::Shop},
                 {6, "Sell", sells ? TalkRow::Leads::Sell : TalkRow::Leads::Other}};
    (void)feed(CoreInput{CoreInput::Rows{std::move(rows)}});
    look(200);
  }
  // The game's talk as our press opens it: a line of theirs, then the list.
  void talk_opens(bool has_it = true, bool line_first = true, bool by_us = true) {
    offer = false;
    if (line_first) {
      line = 41;
      look(300);
    }
    if (by_us) (void)feed(CoreInput{CoreInput::TalkOpened{kKeeper, TalkEnd::Opened}});
    if (line_first) look(2'000);
    line = 0;
    window = true;
    look(200);
    GameQuestion q;
    q.body = kKeeper;
    q.id = 11;
    q.list = true;
    q.answers = {{4, "Buy lamps", TalkRow::Leads::Shop, true}};
    if (has_it) q.answers.push_back({6, "Sell", sells ? TalkRow::Leads::Sell : TalkRow::Leads::Other, true});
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
    CHECK_FALSE(r.last.ui.chat.unseen);
    r.talk_opens();
    CHECK(r.last.ui.chat.view == proto::BoxView::Open);
    CHECK(r.last.ui.chat.unseen);  // the same over their list, and nobody sees it
    CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});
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

// On a build whose own talk is told in full (s3.observer, which the owner's has), a line called out while our box is
// open ends no talk of ours: nobody asked for it. This one the player did ask for, by our box, so the box lets go at
// once; else the list comes while it stands, and nothing of ours may answer it.
TEST_CASE("the way in through the core: our talk ends as the game's begins, a line first or the list at once") {
  for (const bool line_first : {true, false}) {
    for (const float far_m : {2.0f, 3.6f}) {
      CAPTURE(line_first);
      CAPTURE(far_m);
      Stall r(true, "2.7.2.0-ww");
      r.far_m = far_m;
      r.box();
      REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
      (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
      r.look(200);
      REQUIRE(r.open_talk.size() == 1);
      r.talk_opens(true, line_first);
      CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});
      CHECK(r.way == std::vector<What>{What::Asked, What::Opened, What::Chosen});
      CHECK(r.toasts.empty());
    }
  }
}

// The same with the game's own key, which the player has while no box of ours is up: a talk of ours that is still on
// its way, its box gone, holds its pages for a line called out, and ends for a talk. Their list then has its own box.
TEST_CASE("the game's own key beside an open talk of ours: the list of theirs is answered all the same") {
  for (const bool waits : {false, true}) {  // a reply of theirs is still to come
    for (const bool line_first : {true, false}) {
      CAPTURE(waits);
      CAPTURE(line_first);
      Stall r(true, "2.7.2.0-ww");
      r.far_m = 3.6f;
      r.box();
      if (waits) {
        (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Is the ford open?", {}, {}}});
        r.look(200);
        REQUIRE(r.calls == 1);
      }
      (void)r.event(proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}});
      r.look(500);
      REQUIRE(r.last.ui.chat.view != proto::BoxView::Open);
      r.talk_opens(true, line_first, false);
      CHECK(r.last.ui.chat.view == proto::BoxView::Closed);  // it is the player's to open (the owner, 2027-01-02)
      REQUIRE(r.last.ui.hint);
      CHECK(r.last.ui.hint->verb == proto::HintVerb::Answer);
      (void)r.event(proto::UiEvent{proto::UiEvent::OpenChat{{}}});
      r.look(200);
      CHECK(r.last.ui.chat.view == proto::BoxView::Open);
      CHECK_FALSE(r.last.ui.chat.unseen);
      CHECK(r.last.ui.chat.offers == std::vector<std::string>{"Buy lamps", "Sell", "Leave"});
      CHECK(r.chosen.empty());
      CHECK(r.open_talk.empty());
    }
  }
}

// What a person calls out takes no offer away, and ends no talk of ours: the box stays, and so does what was typed.
TEST_CASE("the way in through the core: a line called out beside an open box is no talk") {
  Stall r(true, "2.7.2.0-ww");
  r.box();
  r.line = 41;
  r.look(1'500);
  r.line = 0;
  r.look(500);
  CHECK(r.last.ui.chat.view == proto::BoxView::Open);
  CHECK(r.toasts.empty());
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
  CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 0, 4, 3}});
}

// The owner, 2027-01-01: the player's own goods on the floating menu, where the one beside them buys.
TEST_CASE(
    "the way in through the core: what the player would sell shows beside them, and its button leads to that entry") {
  Stall r;
  r.sells = true;
  r.box();
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Can I sell you something?", {}, {}}});
  r.look(200);
  REQUIRE(r.last.ui.person);
  CHECK(r.last.ui.person->open == 6);
  CHECK(r.last.ui.person->selling);
  CHECK(r.calls == 1);         // a line of the Tarnished's, answered as any other
  CHECK(r.open_talk.empty());  // and nothing of the game's opened yet
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"And what do you sell?", {}, {}}});
  r.look(200);
  REQUIRE(r.last.ui.person);
  CHECK(r.last.ui.person->open == 4);
  CHECK_FALSE(r.last.ui.person->selling);
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
  r.look(200);
  REQUIRE(r.last.ui.person);
  CHECK(r.last.ui.person->open == 6);
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
  r.look(200);
  CHECK(r.open_talk == std::vector<proto::ChrHandle>{kKeeper});
  r.talk_opens();
  CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});
}

// The owner, 2027-01-01: the entries on the screen beside somebody can be pressed, with no box of ours open.
TEST_CASE("an entry pressed beside somebody: said to them, or the game's own page of it, and no box comes") {
  const auto ask = [](const char* words, proto::ChrHandle whom = kKeeper) {
    return proto::UiEvent{proto::UiEvent::Ask{whom, words}};
  };
  SUBCASE("a line of the Tarnished's, the talk begun for it") {
    Stall r;
    r.beside();
    REQUIRE(r.last.ui.person);
    CHECK_FALSE(r.last.ui.person->talking);
    // What is kept of it, in the journey and for the logs: that the Tarnished turned to their wares. The entry's words
    // are the game's, and no box has shown the list in this talk.
    std::vector<std::string> titles;
    CallRecord calls;
    const auto take = [&] {
      for (const CallNote& n : r.last.calls) calls.note(n, 1000);
      for (const auto& q : r.last.requests) {
        const auto told = calls.game_titles(q.id);
        titles.assign(told.begin(), told.end());
      }
    };
    (void)r.event(ask("Buy lamps"));
    take();
    CHECK(r.last.ui.chat.view != proto::BoxView::Open);
    CHECK(r.last.ui.chat.state != proto::ConvState::Closed);
    CHECK(r.kept == std::vector<std::string>{std::string(kToTheirWares)});
    CHECK(std::find(titles.begin(), titles.end(), "Buy lamps") != titles.end());
    r.look(200);
    CHECK(r.calls == 1);
    CHECK(r.last.ui.chat.view != proto::BoxView::Open);
    REQUIRE(r.last.ui.person);
    CHECK(r.last.ui.person->talking);
    CHECK(r.last.ui.person->open == 4);  // and their goods beside them
    CHECK(r.open_talk.empty());
    // Once more in the same talk, its box gone.
    (void)r.event(ask("Buy lamps"));
    r.look(200);
    CHECK(r.last.ui.chat.view != proto::BoxView::Open);
  }
  // The owner, 2027-01-02: "can you make it so that the floating NPC menu does not open up with chatbox? those should
  // open/close separately."
  SUBCASE("the box and the goods have nothing to do with each other") {
    Stall r;
    r.beside();
    (void)r.event(ask("Buy lamps"));
    r.look(200);
    const auto goods = [&] { return r.last.ui.person && r.last.ui.person->open == 4; };
    REQUIRE(goods());
    // The box opened over them, and closed: the goods stay.
    (void)r.event(proto::UiEvent{proto::UiEvent::OpenChat{}});
    r.look(200);
    REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
    CHECK(goods());
    (void)r.event(proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, {}, {}}});
    r.look(20'000);
    REQUIRE(r.last.ui.chat.view != proto::BoxView::Open);
    CHECK(goods());
    (void)r.event(proto::UiEvent{proto::UiEvent::PutAway{}});
    r.look(200);
    REQUIRE(r.last.ui.person);
    CHECK_FALSE(r.last.ui.person->open);
    // An entry pressed beside the open box leaves it open, with what is typed in it.
    r.box();
    (void)r.event(ask("Buy lamps"));
    CHECK(r.last.ui.chat.view == proto::BoxView::Open);
    r.look(3'000);
    CHECK(r.last.ui.chat.view == proto::BoxView::Open);
    CHECK(goods());
  }
  SUBCASE("they stay past the end of a talk in which nothing more is said") {
    Stall r;
    r.beside();
    (void)r.event(ask("Buy lamps"));
    r.look(150'000);
    REQUIRE(r.last.ui.chat.state == proto::ConvState::Closed);
    REQUIRE(r.last.ui.person);
    CHECK(r.last.ui.person->open == 4);
    // The game offers no talk while the player looks elsewhere, or goes a few steps; and they go as the player does.
    r.offer = false;
    r.bearing = 170.0f;
    r.far_m = 9.0f;
    r.look(5'000);
    REQUIRE(r.last.ui.person);
    CHECK(r.last.ui.person->open == 4);
    CHECK_FALSE(r.last.ui.person->name.empty());
    r.far_m = 60.0f;
    r.look(1'000);
    CHECK_FALSE(r.last.ui.person);
  }
  SUBCASE("a fight puts them away for good") {
    Stall r;
    r.beside();
    (void)r.event(ask("Buy lamps"));
    r.look(200);
    REQUIRE(r.last.ui.person);
    REQUIRE(r.last.ui.person->open == 4);
    CHECK_FALSE(r.last.ui.person->fight);
    r.hp = 300;
    r.look(300);
    REQUIRE(r.last.ui.person);
    CHECK(r.last.ui.person->fight);
    CHECK_FALSE(r.last.ui.person->open);
    r.look(10'000);
    REQUIRE(r.last.ui.person);
    CHECK_FALSE(r.last.ui.person->fight);
    CHECK_FALSE(r.last.ui.person->open);
  }
  SUBCASE("what leads to a page of the game's needs no talk of ours") {
    Stall r;
    r.beside();
    const std::size_t before = r.calls;
    (void)r.event(ask("Sell"));
    REQUIRE(r.last.ui.person);
    CHECK(r.last.ui.person->leads);
    r.look(200);
    CHECK(r.open_talk == std::vector<proto::ChrHandle>{kKeeper});
    CHECK(r.calls == before);
    r.talk_opens();
    CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});
    CHECK(r.calls == before);
  }
  SUBCASE("somebody else's entry came too late") {
    Stall r;
    r.beside();
    (void)r.event(ask("Buy lamps", proto::ChrHandle{0x999}));
    r.look(200);
    CHECK(r.calls == 0);
    CHECK(r.open_talk.empty());
    CHECK(r.last.ui.chat.state == proto::ConvState::Closed);
  }
  SUBCASE("what was typed before waits for the next box") {
    Stall r;
    r.box();
    (void)r.event(proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "And the ferry?", {}}});
    r.look(500);
    REQUIRE(r.last.ui.chat.view != proto::BoxView::Open);
    (void)r.event(ask("Buy lamps"));
    r.look(200);
    CHECK(r.calls == 1);
    (void)r.event(proto::UiEvent{proto::UiEvent::OpenChat{}});
    CHECK(r.last.ui.chat.view == proto::BoxView::Open);
    CHECK(r.last.ui.chat.draft == "And the ferry?");
  }
  // An entry clicked beside the box while half a line stands in it: the box goes with the click (`leaves`), or as the
  // game's own talk comes, and answers with what was in it.
  SUBCASE("half a line in the box as an entry beside it is clicked stands in the next box") {
    for (const char* entry : {"Buy lamps", "Sell"}) {
      for (const bool leaves : {true, false}) {
        CAPTURE(entry);
        CAPTURE(leaves);
        Stall r(true, "2.7.2.0-ww");  // whose own talk is told, so that our box lets go as it begins
        r.box();
        REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
        const proto::UiEvent half{proto::UiEvent::Close{proto::CloseReason::Shut, "And the fer", {}}};
        (void)r.event(proto::UiEvent{proto::UiEvent::Submit{entry, {}, leaves}});
        bool shut = false;
        const auto goes = [&] {
          if (shut || r.last.ui.chat.view == proto::BoxView::Open) return;
          (void)r.event(half);
          shut = true;
        };
        goes();
        r.look(200);
        goes();
        if (std::string_view(entry) == "Sell") {
          r.offer = false;
          r.line = 41;  // their own first words: our box lets go here, and another stands with their list later
          r.look(200);
          goes();
          CHECK(shut);
          r.talk_opens();
          CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});
          (void)r.feed(CoreInput{CoreInput::Chosen{11, ChoiceEnd::Done}});
          r.window = false;
          (void)r.feed(CoreInput{CoreInput::Question{}});
          r.offer = true;
          r.look(6'000);
        }
        if (!shut) {
          CHECK_FALSE(leaves);  // the box is still there, with what stands in it
          continue;
        }
        (void)r.event(proto::UiEvent{proto::UiEvent::OpenChat{}});
        r.look(200);
        REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
        CHECK(r.last.ui.chat.draft == "And the fer");
        CHECK(r.kept.size() <= 1);
      }
    }
  }
  // An entry is no draft: in the box it would be joined with what the player types, and be known as the game's no more.
  SUBCASE("one that waited for their answer as the talk ended is gone with it") {
    for (const bool boxed : {false, true}) {
      CAPTURE(boxed);
      Stall r;
      if (boxed) {
        r.box();
      } else {
        r.beside();
      }
      const auto press = [&](const char* words) {
        (void)r.event(boxed ? proto::UiEvent{proto::UiEvent::Submit{words, {}, {}}} : ask(words));
      };
      press("Buy lamps");
      press("Buy lamps");  // their answer to the first is still to come
      r.look(200);
      CHECK(r.calls == 1);
      REQUIRE(r.kept == std::vector<std::string>{std::string(kToTheirWares)});
      r.far_m = 60.0f;  // they are left standing
      r.look(20'000);
      REQUIRE(r.last.ui.chat.state == proto::ConvState::Closed);
      r.far_m = 2.0f;
      r.look(6'000);
      r.box();
      REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
      CHECK(r.last.ui.chat.draft.empty());
      CHECK_FALSE(r.told("Buy lamps"));
      const std::string line = r.last.ui.chat.draft + " And the ferry?";
      (void)r.event(proto::UiEvent{proto::UiEvent::Submit{line, {}, {}}});
      r.look(200);
      CHECK(r.kept == std::vector<std::string>{std::string(kToTheirWares), "And the ferry?"});
    }
  }
  SUBCASE("and what the player typed themselves comes back as before") {
    Stall r;
    r.box();
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Is the ford open?", {}, {}}});
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"And the ferry?", {}, {}}});
    r.look(200);
    r.far_m = 60.0f;
    r.look(20'000);
    REQUIRE(r.last.ui.chat.state == proto::ConvState::Closed);
    r.far_m = 2.0f;
    r.look(6'000);
    r.box();
    CHECK(r.last.ui.chat.draft == "And the ferry?");
  }
}

// ---- "Buy" in one go (purchase.hpp) ----

namespace {

// The goods of the keeper's first entry, open beside them.
void at_goods(Stall& r) {
  r.box();
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Buy lamps", {}, {}}});
  (void)r.feed(CoreInput{CoreInput::WaresNow{{{101, 300}, {102, 1'200}, {103, 0}}}});
  r.look(200);
  REQUIRE(r.last.ui.person);
  REQUIRE(r.last.ui.person->open == 4);
}

}  // namespace

TEST_CASE("\"Buy\" in one go through the core: the way in, then the shell is asked for that one good, once") {
  Stall r(true, "", true);
  at_goods(r);
  CHECK(r.last.ui.person->buys);
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
  r.look(200);
  CHECK(r.open_talk == std::vector<proto::ChrHandle>{kKeeper});
  CHECK(r.buys.empty());  // the shop isn't open yet
  r.talk_opens();
  CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 0, 4, 3}});
  CHECK(r.buys == std::vector<BuyGood>{{kKeeper, 101, 300, false, 1}});
  const std::size_t before = r.calls;
  (void)r.feed(CoreInput{CoreInput::Chosen{11, ChoiceEnd::Done}});
  r.runes -= 300;
  (void)r.feed(CoreInput{CoreInput::BuyOver{r.buys.at(0), BuyEnd::Bought}});
  r.look(300);
  CHECK(r.told("Bought, for 300 runes."));
  CHECK(r.buys.size() == 1);
  CHECK(r.calls == before);  // nobody says anything to it
  REQUIRE(r.bought.size() == 2);
  CHECK(r.bought[0].what == BuyNote::What::Asked);
  CHECK(r.bought[1].what == BuyNote::What::Over);
  CHECK(r.bought[1].end == BuyEnd::Bought);
}

// The list of the game's stands again as its page is shut: the shell reads it anew.
namespace {
void list_again(Stall& r, std::uint32_t id) {
  r.window = true;
  GameQuestion q;
  q.body = kKeeper;
  q.id = id;
  q.list = true;
  q.answers = {{4, "Buy lamps", TalkRow::Leads::Shop, true},
               {6, "Sell", TalkRow::Leads::Other, true},
               {9, "Leave", TalkRow::Leads::Leave, true}};
  q.whole = true;
  (void)r.feed(CoreInput{CoreInput::Question{std::move(q)}});
  r.look(200);
}
}  // namespace

TEST_CASE(
    "\"Buy\" in one go through the core: the goods stand beside the game's list, and the next one goes from there") {
  Stall r(true, "", true);
  at_goods(r);
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
  r.look(200);
  r.talk_opens();
  REQUIRE(r.buys.size() == 1);
  CHECK_FALSE(r.last.ui.person);
  (void)r.feed(CoreInput{CoreInput::Chosen{11, ChoiceEnd::Done}});
  (void)r.feed(CoreInput{CoreInput::Question{}});  // the game's page stands there
  r.window = false;
  const auto back = [&](BuyEnd end) {
    (void)r.feed(CoreInput{CoreInput::BuyOver{r.buys.back(), end}});
    r.look(300);
    CHECK_FALSE((r.last.ui.person && !r.last.ui.person->covered));  // not over that page
    list_again(r, 12);
  };
  SUBCASE("bought, or the way was only found") {
    BuyEnd end = BuyEnd::Bought;
    SUBCASE("bought") {}
    SUBCASE("found") { end = BuyEnd::Shown; }
    back(end);
    REQUIRE(r.last.ui.person);
    CHECK(r.last.ui.person->open == 4);
    CHECK_FALSE(r.last.ui.person->covered);
    CHECK(r.last.ui.person->buys);
    CHECK(r.last.ui.chat.view != proto::BoxView::Open);
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
    r.look(300);
    CHECK_FALSE(r.last.ui.person);   // the list takes the choice
    CHECK(r.open_talk.size() == 1);  // no talk is opened anew
    REQUIRE(r.chosen.size() == 2);
    CHECK(r.chosen.back().id == 12);
    REQUIRE(r.buys.size() == 2);
    CHECK(r.buys.back().ware == 101);
  }
  SUBCASE("put away by the player: it stays away, in the talk and after it") {
    back(BuyEnd::Bought);
    (void)r.event(proto::UiEvent{proto::UiEvent::PutAway{}});
    r.look(300);
    CHECK_FALSE(r.last.ui.person);
  }
  SUBCASE("the player took the shop over: nothing of ours over their list until the talk ends") {
    back(BuyEnd::Player);
    CHECK_FALSE(r.last.ui.person);
  }
}

TEST_CASE("\"Buy\" through the core: the goods outlast our talk, and so does their button") {
  for (const bool in_one_go : {false, true}) {
    CAPTURE(in_one_go);
    Stall r(true, "", in_one_go);
    at_goods(r);
    (void)r.event(proto::UiEvent{proto::UiEvent::Close{}});
    for (int i = 0; i < 40 && r.last.ui.chat.state != proto::ConvState::Closed; ++i) r.look(5'000);
    REQUIRE(r.last.ui.chat.state == proto::ConvState::Closed);
    REQUIRE(r.last.ui.person);
    REQUIRE(r.last.ui.person->open == 4);
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
    r.look(200);
    CHECK(r.open_talk.size() == 1);
    r.talk_opens();
    CHECK(r.chosen.size() == 1);
    CHECK(r.buys.size() == (in_one_go ? 1 : 0));
  }
}

TEST_CASE(
    "\"Buy\" in one go through the core: what the runes don't reach opens nothing, and what isn't for runes does") {
  {
    Stall r(true, "", true);
    at_goods(r);
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{102}});
    r.look(200);
    CHECK(r.open_talk.empty());
    CHECK(r.told("You need 200 more runes for it."));
  }
  {
    Stall r(true, "", true);
    at_goods(r);
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{103}});
    r.look(200);
    CHECK(r.open_talk.size() == 1);
    r.talk_opens();
    CHECK(r.chosen.size() == 1);
    CHECK(r.buys.empty());
    CHECK(r.told("buy it in the shop yourself"));
  }
}

TEST_CASE(
    "\"Buy\" in one go through the core: what the shell has in hand outlives new content, and is taken back where "
    "the core's own part fails") {
  Stall r(true, "", true);
  at_goods(r);
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
  r.look(200);
  SUBCASE("new content while the shell buys: its end is told") {
    r.talk_opens();
    REQUIRE(r.buys.size() == 1);
    REQUIRE(r.core.load_content(content_with_overrides(), Realm::Eval).empty());
    r.look(200);
    CHECK_FALSE(r.last.buy_off);
    (void)r.feed(CoreInput{CoreInput::BuyOver{r.buys.at(0), BuyEnd::Bought}});
    r.look(200);
    CHECK(r.told("Bought, for 300 runes."));
  }
  SUBCASE("new content on the way in: nothing is asked for, and the button is free again") {
    REQUIRE(r.core.load_content(content_with_overrides(), Realm::Eval).empty());
    r.look(Purchase::kMostMs + 1'000);
    CHECK(r.buys.empty());
    CHECK_FALSE(r.told("Nothing was bought"));
  }
  SUBCASE("the part fails while the shell buys") {
    r.talk_opens();
    REQUIRE(r.buys.size() == 1);
    (void)r.feed(CoreInput{CoreInput::Break{Part::Remarks}});
    CHECK(r.last.buy_off);
    CHECK_FALSE(r.last.buy);
    (void)r.feed(CoreInput{CoreInput::BuyOver{r.buys.at(0), BuyEnd::Gone}});
    r.look(200);
    CHECK_FALSE(r.last.buy_off);  // said once
    CHECK_FALSE(r.told("The shop closed"));
    CHECK(r.buys.size() == 1);
  }
}

TEST_CASE("\"Buy\" in one go through the core: switched off it only leads into the shop") {
  Stall r(true, "", false);
  at_goods(r);
  CHECK(r.last.ui.person->way_in);
  CHECK_FALSE(r.last.ui.person->buys);
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{102}});  // dearer than the runes held: the player's to see there
  r.look(200);
  r.talk_opens();
  CHECK(r.chosen.size() == 1);
  CHECK(r.buys.empty());
  CHECK(r.bought.empty());
}

TEST_CASE("\"Buy\" in one go through the core: after a wrong sum the button only leads into the shop again") {
  Stall r(true, "", true);
  at_goods(r);
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
  r.look(200);
  r.talk_opens();
  REQUIRE(r.buys.size() == 1);
  (void)r.feed(CoreInput{CoreInput::BuyOver{r.buys.at(0), BuyEnd::Wrong}});
  r.look(200);
  CHECK(r.told("look among your things"));
  r.window = false;
  (void)r.feed(CoreInput{CoreInput::Question{}});
  r.offer = true;
  r.look(8'000);
  r.box();
  REQUIRE(r.last.ui.person);
  CHECK(r.last.ui.person->way_in);
  CHECK_FALSE(r.last.ui.person->buys);
}

TEST_CASE("\"Buy\" in one go through the core: it belongs to its own way, and not to another page that is opened") {
  SUBCASE("the page for selling is on its way, asked for with a thing that isn't sold for the player") {
    Stall r(true, "", true);
    r.sells = true;
    at_goods(r);
    (void)r.feed(CoreInput{CoreInput::WaresNow{{{7, 40}}, true}});
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
    r.look(200);
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{8}});
    r.look(200);
    REQUIRE(r.open_talk.size() == 1);
    REQUIRE(r.told("This one is yours to sell"));
    (void)r.event(proto::UiEvent{proto::UiEvent::Ask{kKeeper, "Buy lamps"}});
    r.look(200);
    REQUIRE(r.last.ui.person);
    REQUIRE(r.last.ui.person->open == 4);
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
    r.look(200);
    r.talk_opens();
    CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});  // "Sell", as it was asked for first
    CHECK(r.buys.empty());
    CHECK(r.bought.size() == 1);
  }
  SUBCASE("another entry is asked for while the purchase still waits for the game's offer") {
    Stall r(true, "", true);
    at_goods(r);
    r.offer = false;
    r.look(200);
    (void)r.event(proto::UiEvent{proto::UiEvent::Buy{101}});
    r.look(200);
    REQUIRE(r.open_talk.empty());
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
    r.offer = true;
    r.look(200);
    REQUIRE(r.open_talk.size() == 1);
    r.talk_opens();
    CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});
    CHECK(r.buys.empty());
  }
}

TEST_CASE("\"Sell\" in one go through the core: a lock of its own, and the shell told that it is a sale") {
  Stall r(true, "", true);
  r.sells = true;
  at_goods(r);
  (void)r.feed(CoreInput{CoreInput::WaresNow{{{7, 40}}, true}});
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
  r.look(200);
  REQUIRE(r.last.ui.person);
  CHECK(r.last.ui.person->selling);
  CHECK(r.last.ui.person->buys);
  (void)r.event(proto::UiEvent{proto::UiEvent::Buy{7}});
  r.look(200);
  CHECK(r.open_talk == std::vector<proto::ChrHandle>{kKeeper});
  r.talk_opens();
  CHECK(r.chosen == std::vector<ChosenAnswer>{{11, 1, 6, 3}});
  CHECK(r.buys == std::vector<BuyGood>{{kKeeper, 7, 40, true, 1}});
  (void)r.feed(CoreInput{
      CoreInput::BuyOver{{kKeeper, 7, 40, false, 1}, BuyEnd::Wrong}});  // a purchase's answer is not the sale's
  r.look(200);
  CHECK(r.bought.size() == 1);
  (void)r.feed(CoreInput{CoreInput::BuyOver{r.buys.at(0), BuyEnd::Wrong}});
  r.look(200);
  REQUIRE(r.bought.size() == 2);
  CHECK(r.bought[1].selling);
  CHECK(r.told("look among your things"));
  // Shut for selling until the next start, and for buying not.
  r.window = false;
  (void)r.feed(CoreInput{CoreInput::Question{}});
  r.offer = true;
  r.look(8'000);
  r.box();
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
  r.look(200);
  REQUIRE(r.last.ui.person);
  CHECK(r.last.ui.person->selling);
  CHECK_FALSE(r.last.ui.person->buys);
  (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Buy lamps", {}, {}}});
  r.look(200);
  CHECK_FALSE(r.last.ui.person->selling);
  CHECK(r.last.ui.person->buys);
}

TEST_CASE("the way in through the core: what stops it") {
  SUBCASE("too far off for the game's own talk") {
    Stall r;
    r.box();
    r.offer = false;
    r.look(300);
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
    r.look(200);
    CHECK_FALSE(r.told("the game doesn't offer the talk from here"));  // it may be back in a moment
    r.look(WayIn::kOfferMs);
    CHECK(r.open_talk.empty());
    CHECK(r.told("the game doesn't offer the talk from here"));
  }
  SUBCASE("their list hasn't got it: the player is told, and the list is theirs, with no box over it") {
    Stall r;
    r.box();
    (void)r.event(proto::UiEvent{proto::UiEvent::Submit{"Sell", {}, {}}});
    r.look(200);
    r.talk_opens(false);
    CHECK(r.chosen.empty());
    CHECK(r.told("isn't on"));
    CHECK(r.last.ui.chat.view != proto::BoxView::Open);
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
