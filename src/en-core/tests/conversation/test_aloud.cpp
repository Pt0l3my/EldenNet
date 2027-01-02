// A conversation said aloud (SN09 V3; O260): the replies' sentences go to the voice as they come, the pages keep time
// with it, and nothing sounds whose words aren't on the screen. The stub pager gives a sentence a page of its own.
#include <doctest.h>

#include <algorithm>

#include "en/core/voiced.hpp"
#include "rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
using proto::ConvState;

namespace {
using Lines = std::vector<std::string>;

Rig& spoken(Rig& r) {
  r.voice.emplace();
  return r;
}
}  // namespace

TEST_CASE("aloud: a page waits for its sound, stays until it is said, and the next follows; memory is as it was") {
  Rig r;
  spoken(r).open_box();
  r.voice->ms_a_letter = 100;
  r.say("Where does the road go?");
  r.delta("The road runs east of here. Mind");
  CHECK(r.voice->made == Lines{"The road runs east of here."});  // asked for before the next sentence is there
  CHECK(r.voice->who == Lines{"lantern_keeper"});
  CHECK_FALSE((r.page() && r.page()->kind == proto::PageKind::Speech));
  CHECK(r.of(Commit::Kind::NpcSaid).empty());
  r.wait(250);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "The road runs east of here.");
  CHECK(r.voice->played == Lines{"The road runs east of here."});
  CHECK(r.of(Commit::Kind::NpcSaid).size() == 1);
  r.delta(" the dark between the lamps.");
  r.finish();
  CHECK(r.voice->made.size() == 2);
  r.wait(2100);  // 22 letters of 100 ms: longer than its reading, which the stub makes 1.8 s
  CHECK(r.page()->text == "The road runs east of here.");
  CHECK(r.voice->played.size() == 1);
  r.wait(450);
  CHECK(r.page()->text == "Mind the dark between the lamps.");
  CHECK(r.voice->played == Lines{"The road runs east of here.", "Mind the dark between the lamps."});
  CHECK(r.page()->last);
  r.wait(3100);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK_FALSE(r.page().has_value());
  CHECK_FALSE(r.voice->cut_short);
  CHECK(r.voice->forgotten == 1);
  CHECK(r.voice->lines.empty());
  CHECK(r.log.events()[2].text == "The road runs east of here. Mind the dark between the lamps.");
}

TEST_CASE("aloud: without a voice for them, with their allowance off, or with none at all, a talk is as it was") {
  const auto times = [](Rig& r) {
    r.open_box();
    r.say("Where does the road go?");
    r.delta("The road runs east of here. ");
    r.finish();
    CHECK(r.page().has_value());  // at once
    const Mono from = r.now;
    while (r.conv.state() != ConvState::Open && r.now < from + 20000) r.wait(50);
    return r.now - from;
  };
  Rig silent;
  const Mono plain = times(silent);
  Rig other;
  spoken(other).voiced = {"wren"};
  CHECK(times(other) == plain);
  CHECK(other.voice->made.empty());
  Rig barred;
  spoken(barred).allows = [](std::size_t, Allow key) { return key != Allow::Tts; };
  CHECK(times(barred) == plain);
  CHECK(barred.voice->made.empty());
}

TEST_CASE("aloud: a voice that fails or comes too late leaves the words as they were") {
  Rig r;
  spoken(r).open_box();
  r.voice->fails = true;
  r.say("Where does the road go?");
  r.delta("The road runs east of here. ");
  r.finish();
  r.wait(100);
  REQUIRE(r.page().has_value());
  r.wait(2500);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK(r.voice->played.empty());

  Rig late;
  spoken(late).open_box();
  late.voice->make_ms = 30000;
  late.say("Where does the road go?");
  late.delta("The road runs east of here. Mind the dark. ");
  late.finish();
  late.wait(Voiced::kWaitMs - 100);
  CHECK_FALSE((late.page() && late.page()->kind == proto::PageKind::Speech));
  late.wait(200);
  REQUIRE(late.page().has_value());
  CHECK(late.page()->text == "The road runs east of here.");
  late.wait(Voiced::kWaitMs + 200);
  CHECK(late.page()->text == "Mind the dark.");  // which waits for no sound again
  late.wait(2000);
  CHECK(late.conv.state() == ConvState::Open);
  CHECK(late.voice->played.empty());
}

TEST_CASE("aloud: a line sent into a reply: the sentence that sounds is the last, and the answer waits for its end") {
  Rig r;
  spoken(r).open_box();
  r.voice->ms_a_letter = 200;
  r.say("Tell me of the lamp.");
  r.delta("It burns here all the night. It burns when nobody comes. ");
  r.wait(500);
  CHECK(r.page()->text == "It burns here all the night.");
  r.say("Enough.");
  r.delta("As you wish, then. ");
  r.finish();
  r.wait(3000);  // past the 2 s a page cut off stays: 23 letters of 200 ms are 4.6 s
  CHECK(r.page()->text == "It burns here all the night.");
  r.wait(2500);
  CHECK(r.page()->text == "As you wish, then.");
  CHECK_FALSE(r.voice->cut_short);
  CHECK(r.voice->played == Lines{"It burns here all the night.", "As you wish, then."});
}

TEST_CASE("aloud: walking away, danger and the game's own talk silence them; after a hold the page is said again") {
  Rig r;
  spoken(r).open_box();
  r.voice->ms_a_letter = 200;
  r.keeper(4.0f);
  r.send("Go on.");
  r.delta("It burns here all the night. ");
  r.finish();
  r.wait(1000);
  CHECK(r.voice->played.size() == 1);
  r.snap.ui.talk_cam = true;
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Held);
  CHECK(r.voice->stops == 1);
  r.wait(2000);
  CHECK(r.voice->stops == 1);
  r.snap.ui.talk_cam = false;
  r.wait(1900);
  CHECK(r.page().has_value());
  CHECK(r.voice->played.size() == 2);
  r.keeper(13.0f);
  r.wait(2500);
  CHECK(r.conv.state() == ConvState::Closed);
  CHECK(r.voice->cut_short);  // in the middle of it
  CHECK(r.voice->lines.empty());
}

TEST_CASE("aloud: the player skips a page: it falls silent and the next is said") {
  Rig r;
  spoken(r).open_box();
  r.voice->ms_a_letter = 200;
  r.say("Tell me of the lamp.");
  r.delta("It burns here all the night. It burns when nobody comes. ");
  r.finish();
  r.wait(500);
  r.skip(r.page()->id);
  r.wait(300);
  CHECK(r.voice->stops == 1);
  CHECK(r.page()->text == "It burns when nobody comes.");
  CHECK(r.voice->played.size() == 2);
}

TEST_CASE("aloud: a reply asked for again leaves nothing of the first with the voice, and a deflection is said") {
  Rig r;
  spoken(r).open_box();
  r.say("Say the word.");
  r.delta("BANNED word. ");
  r.delta("BANNED again. ");
  r.wait(400);
  REQUIRE(r.page().has_value());
  CHECK(r.voice->made == Lines{r.page()->text});
  CHECK(r.voice->played == Lines{r.page()->text});
}

TEST_CASE("aloud: an error inside ends the voice with the talk") {
  Rig r;
  spoken(r).open_box();
  r.voice->ms_a_letter = 200;
  r.say("Tell me of the lamp.");
  r.delta("It burns here all the night. ");
  r.wait(500);
  CHECK(r.voice->played.size() == 1);
  r.fault();
  CHECK(r.voice->lines.empty());
}

namespace {
// The player has a voice too.
Rig& both_spoken(Rig& r) {
  spoken(r).voiced = {"lantern_keeper", "you"};
  return r;
}
}  // namespace

TEST_CASE("aloud: the player's own line is said first, and the answer's first page waits for its end") {
  Rig r;
  both_spoken(r).open_box();
  r.voice->ms_a_letter = 100;
  r.say("Where does the road go?");
  CHECK(r.voice->made == Lines{"Where does the road go?"});  // before anything of the answer is there
  CHECK(r.voice->who == Lines{"you"});
  r.delta("The road runs east of here. ");
  r.finish();
  CHECK(r.voice->who == Lines{"you", "lantern_keeper"});  // made while the player still speaks
  r.wait(1900);                                           // 200 to make and 19 letters of 100 ms
  CHECK(r.voice->played == Lines{"Where does the road go?"});
  CHECK_FALSE((r.page() && r.page()->kind == proto::PageKind::Speech));
  CHECK(r.of(Commit::Kind::NpcSaid).empty());
  r.wait(600);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "The road runs east of here.");
  CHECK(r.voice->played == Lines{"Where does the road go?", "The road runs east of here."});
  r.wait(6000);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK_FALSE(r.voice->cut_short);
  CHECK(r.voice->lines.empty());
}

// The owner, 2027-01-02: "the player should not pronounce choices made from the NPC menu, unless they are conversation
// related."
TEST_CASE("aloud: an entry of somebody's list is said in the player's voice where it is talk, and no other is") {
  struct Kind {
    TalkRow::Leads leads;
    bool spoken;
    std::string_view kept;
    Trade trade;
  };
  for (const Kind& k : {Kind{TalkRow::Leads::Talk, true, kFromTheList, Trade::None},
                        Kind{TalkRow::Leads::Unknown, true, kFromTheList, Trade::None},
                        Kind{TalkRow::Leads::Other, false, kFromTheList, Trade::None},
                        Kind{TalkRow::Leads::Shop, false, kToTheirWares, Trade::Buy},
                        Kind{TalkRow::Leads::Sell, false, kToOwnGoods, Trade::Sell}}) {
    for (const bool box : {false, true}) {
      CAPTURE(std::string(to_string(k.leads)));
      CAPTURE(box);
      Rig r;
      both_spoken(r);
      const proto::ChrHandle body = r.snap.chars[0].handle;
      r.rows = TalkRows{body, {{3, "An entry", k.leads}}};
      if (box) {
        r.open_box();
      } else {
        r.wait(1000);
      }
      (void)r.ui(proto::UiEvent{proto::UiEvent::Ask{body, "An entry"}});
      CHECK((r.conv.model().chat.view == proto::BoxView::Open) == box);  // one that is open stays so
      REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
      CHECK(r.of(Commit::Kind::PlayerSaid)[0].text == k.kept);
      CHECK((r.voice->made == Lines{"An entry"}) == k.spoken);
      CHECK(r.voice->made.empty() != k.spoken);
      CHECK(r.stub.prompt.trade == k.trade);
      CHECK(r.stub.prompt.recap_lines == (k.trade == Trade::None ? Lines{"An entry"} : Lines{}));
      r.delta("Well then. ");
      r.finish();
      r.wait(9000);
      CHECK(r.voice->played.back() == "Well then.");
    }
  }
}

TEST_CASE("aloud: the player's line is said once, whoever is picked to answer it, and whenever the box moves to them") {
  const std::string line = "Will you mend my net?";
  const auto times = [&](const Rig& r) { return std::count(r.voice->made.begin(), r.voice->made.end(), line); };
  Rig r;
  r.add(character(kWren, 4100, 6.0f, 40.0f));
  r.hears = std::vector<std::string>{"lantern_keeper", "wren"};
  r.decisions = true;
  spoken(r).voiced = {"lantern_keeper", "wren", "you"};
  r.open_box();
  SUBCASE("at once") {
    r.say(line);
    CHECK(times(r) == 1);  // before anybody is picked
    r.wait(300);           // it sounds while the pick runs
    CHECK(r.voice->played == Lines{line});
  }
  SUBCASE("behind a page that is still up") {
    r.say("Go on.");
    r.picked("A");
    r.delta("One. Two. ");
    r.wait(2500);
    REQUIRE(r.page().has_value());
    r.say(line);
    CHECK(times(r) == 1);
  }
  r.picked("B");
  r.wait(9000);
  REQUIRE(r.conv.partner() == "wren");
  CHECK(times(r) == 1);
  r.delta("It will hold. ");
  r.finish();
  r.wait(9000);
  CHECK(times(r) == 1);
  CHECK(r.voice->played.back() == "It will hold.");
  CHECK(r.conv.state() == ConvState::Open);
  r.say(line);  // the same words sent once more are another line
  CHECK(times(r) == 2);
}

TEST_CASE("aloud: an answer that comes after the player's line has ended comes at once") {
  Rig r;
  both_spoken(r).open_box();
  r.say("Go on.");
  r.wait(3000);
  CHECK(r.voice->played == Lines{"Go on."});
  r.wait(50);
  r.delta("It burns here all the night. ");
  r.finish();
  r.wait(250);  // its own sound alone
  REQUIRE(r.page().has_value());
  CHECK(r.page()->kind == proto::PageKind::Speech);
}

TEST_CASE("aloud: a long line of the player's is said sentence by sentence, and no answer is given up behind it") {
  Rig r;
  both_spoken(r).open_box();
  r.voice->ms_a_letter = 400;
  r.say("I have walked the whole of the marsh road. Nobody was there. Where have they gone, all of them?");
  CHECK(r.voice->made == Lines{"I have walked the whole of the marsh road.", "Nobody was there.",
                               "Where have they gone, all of them?"});
  r.delta("The road runs east of here. ");
  r.finish();
  r.wait(25'000);  // past the 20 s an answer has to come
  CHECK(r.of(Commit::Kind::NpcSaid).empty());
  CHECK(r.conv.state() == ConvState::Awaiting);
  r.wait(8'000);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->text == "The road runs east of here.");
}

TEST_CASE("aloud: a voice that fails for the player's line, a fight, and the skip key let the answer come at once") {
  Rig failing;
  both_spoken(failing).open_box();
  failing.voice->fails = true;
  failing.say("Where does the road go?");
  failing.delta("The road runs east of here. ");
  failing.finish();
  failing.wait(400);
  REQUIRE(failing.page().has_value());
  CHECK(failing.page()->kind == proto::PageKind::Speech);

  Rig fight;
  both_spoken(fight).open_box();
  fight.voice->ms_a_letter = 200;
  fight.say("Where does the road go?");
  fight.combat = true;
  fight.delta("The road runs east of here. ");
  fight.finish();
  fight.wait(400);
  REQUIRE(fight.page().has_value());
  CHECK(fight.page()->kind == proto::PageKind::Speech);

  Rig skipped;
  both_spoken(skipped).open_box();
  skipped.voice->ms_a_letter = 200;
  skipped.say("Where does the road go?");
  skipped.delta("The road runs east of here. ");
  skipped.finish();
  skipped.wait(400);
  REQUIRE(skipped.page().has_value());
  CHECK(skipped.page()->kind == proto::PageKind::Card);
  skipped.skip(skipped.page()->id);
  CHECK(skipped.voice->cut_short);
  skipped.wait(100);
  CHECK(skipped.page()->kind == proto::PageKind::Speech);
}

TEST_CASE("aloud: the player's line waits for the partner's last sentence, and the game's own talk silences it") {
  Rig r;
  both_spoken(r).open_box();
  r.voice->ms_a_letter = 100;
  r.say("Tell me of the lamp.");
  r.delta("It burns here all the night. It burns when nobody comes. ");
  r.wait(2500);
  CHECK(r.voice->played == Lines{"Tell me of the lamp.", "It burns here all the night."});
  r.say("Enough of the lamp.");
  r.wait(500);
  CHECK(r.voice->who == Lines{"you", "lantern_keeper", "lantern_keeper", "you"});
  CHECK(r.voice->played.size() == 2);  // the keeper still speaks
  r.wait(2500);
  CHECK(r.voice->played == Lines{"Tell me of the lamp.", "It burns here all the night.", "Enough of the lamp."});
  CHECK_FALSE(r.voice->cut_short);
  r.keeper(4.0f);
  r.snap.ui.talk_cam = true;  // the game's own talk, with somebody else
  r.wait(250);
  CHECK(r.conv.state() == ConvState::Held);
  CHECK(r.voice->cut_short);
  CHECK(r.voice->lines.empty());
}
