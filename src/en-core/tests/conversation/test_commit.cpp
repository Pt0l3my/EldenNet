// Commit on display (DESIGN §8.5, NPC §8.7): the first PageShown makes the NpcSaid and each later one grows it, a page
// never acknowledged is never committed, acks are taken 500 ms after an end, a duplicate is ignored, and a late skip
// never ends the page after the one it was meant for. All data is invented.
#include <doctest.h>

#include <string>

#include "rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

TEST_CASE("a page that is sealed and put up but never acknowledged is never committed") {
  Rig r;
  r.auto_ack = false;
  r.open_box();
  r.say("Speak.");
  r.delta("Unseen words. ");
  REQUIRE(r.page().has_value());
  CHECK(r.page()->kind == proto::PageKind::Speech);
  r.wait(5000);  // no PageShown: the page holds its place, unacknowledged, and nothing is committed
  CHECK(r.of(Commit::Kind::NpcSaid).empty());
  r.say("Never mind.");  // queued: nothing of the reply has shown
  r.close(proto::CloseReason::Escape);  // the box closes; the reply would pace out (there is no second Esc, WHY§461)
  r.keeper(13.0f);                      // walking away ends it at once, the unshown dropped (NPC §5.7)
  r.wait(2500);
  REQUIRE(r.ended == std::vector<EndReason>{EndReason::WalkedAway});
  r.wait(1000);
  CHECK(r.of(Commit::Kind::NpcSaid).empty());
  CHECK(r.of(Commit::Kind::PlayerSaid).size() == 1);  // the queued line was never sent, never committed
  for (const LoggedEvent& e : r.log.events()) CHECK(e.text.find("Unseen") == std::string::npos);
}

TEST_CASE("the ack of the first page creates the NpcSaid, later acks grow it, duplicates are ignored") {
  Rig r;
  r.auto_ack = false;
  r.open_box();
  r.send("Speak.");  // the box gone with it: the reply shows page by page alone
  r.delta("One. Two. ");
  r.finish();
  const proto::PageId first = r.page()->id;
  CHECK(first.index == 0);
  r.shown(first);
  r.shown(first);  // a duplicate
  REQUIRE(r.of(Commit::Kind::NpcSaid).size() == 1);
  r.wait(2100);
  REQUIRE(r.page().has_value());
  CHECK(r.page()->id.index == 1);
  CHECK(r.of(Commit::Kind::NpcPage).empty());  // put up, not yet shown
  r.shown(r.page()->id);
  REQUIRE(r.of(Commit::Kind::NpcPage).size() == 1);
  CHECK(r.of(Commit::Kind::NpcPage)[0].page == 1);
  r.shown(proto::PageId{first.conv, first.reply, 7});  // a page that was never put up
  CHECK(r.of(Commit::Kind::NpcPage).size() == 1);
  CHECK(r.log.events().back().text == "One. Two.");
}

TEST_CASE("after an end, the last reply's acks are taken for 500 ms, and no later") {
  for (const Mono late : {Mono{400}, Mono{600}}) {
    CAPTURE(late);
    Rig r;
    r.auto_ack = false;
    r.open_box();
    r.say("Speak.");
    r.delta("Seen at the last moment. ");
    const proto::PageId id = r.page()->id;
    r.loading = true;  // a loading screen: the conversation ends at once
    r.step();
    REQUIRE(r.ended == std::vector<EndReason>{EndReason::Travel});
    r.now += late;
    r.loading = false;
    r.shown(id);
    CHECK(r.of(Commit::Kind::NpcSaid).size() == (late <= 500 ? 1u : 0u));
  }
}

TEST_CASE("Tab ends a page's hold, no sooner than 300 ms after it showed; a late skip never ends the next page") {
  Rig r;
  r.open_box();
  r.say("Speak.");
  r.delta("One. Two. Three. ");
  r.finish();
  const proto::PageId first = r.page()->id;
  r.wait(100);
  r.skip(first);
  r.wait(150);
  CHECK(r.page()->id == first);  // 250 ms: not yet
  r.wait(100);
  CHECK(r.page()->id.index == 1);  // 350 ms: the skip took effect at 300
  r.skip(first);  // late: Tab went down while the first page showed, the event came after it went
  r.wait(1000);
  CHECK(r.page()->id.index == 1);  // the second page holds its full 2 s
  r.wait(1100);
  CHECK(r.page()->id.index == 2);
}

TEST_CASE("a cut-off finalises the NpcSaid with what was shown, marked cut off") {
  Rig r;
  r.open_box();
  r.say("Speak.");
  r.delta("One. Two. ");  // and more to come
  r.wait(2100);
  CHECK(r.page()->text == "Two.");
  r.say("Stop.");
  REQUIRE(r.log.events().size() >= 4);
  const LoggedEvent& said = r.log.events()[2];
  CHECK(said.kind == Commit::Kind::NpcSaid);
  CHECK(said.text == "One. Two.");
  CHECK(said.cut_off);
  CHECK(said.pages == 2);
  CHECK(r.log.events()[3].text == "Stop.");
}

TEST_CASE("the history and the next prompt read only what was shown: the pages, or all that an open box has") {
  Rig r;
  r.auto_ack = false;
  r.open_box();
  r.send("Speak.");
  r.delta("Shown. Not yet. ");
  r.finish();
  r.shown(r.page()->id);
  CHECK(r.log.events().back().text == "Shown.");
  const auto& box = r.last.ui.chat;
  SUBCASE("the box stays away, and the talk ends") {
    r.keeper(13.0f);
    r.wait(2500);
    REQUIRE(r.ended == std::vector<EndReason>{EndReason::WalkedAway});
    for (const LoggedEvent& e : r.log.events()) CHECK(e.text.find("Not yet") == std::string::npos);
  }
  SUBCASE("the box comes back over it") {
    r.open();
    REQUIRE(box.history.size() == 2);
    CHECK(box.history[1].text == "Shown. Not yet.");
    CHECK(r.log.events().back().text == "Shown. Not yet.");
    CHECK(r.log.events().back().pages == 2);
    r.say("And then?");  // read, and answered before its second page came: nothing of it was cut off
    CHECK(r.of(Commit::Kind::CutOff).empty());
    REQUIRE(box.history.size() == 3);
    CHECK(box.history[1].text == "Shown. Not yet.");
    CHECK(box.history[2].text == "And then?");
    REQUIRE(r.stub.prompt.history.size() >= 2);
    CHECK(r.stub.prompt.history[1].text == "Shown. Not yet.");
  }
}

TEST_CASE("the session's log holds the newest 4,096 lines, and a page of one that has left it is lost with it") {
  MemoryLog log;
  Commit c;
  c.persona = "wren";
  c.kind = Commit::Kind::NpcSaid;
  for (std::uint32_t i = 1; i <= MemoryLog::kCapacity + 3; ++i) {
    c.conv = c.reply = i;
    c.text = "Line " + std::to_string(i) + ".";
    log.apply(c);
  }
  REQUIRE(log.events().size() == MemoryLog::kCapacity);
  CHECK(log.dropped() == 3);
  CHECK(log.events().front().text == "Line 4.");
  c.kind = Commit::Kind::NpcPage;
  c.text = "More.";
  c.conv = c.reply = 2;
  log.apply(c);
  CHECK(log.events().size() == MemoryLog::kCapacity);
  CHECK(log.events().front().text == "Line 4.");
  c.conv = c.reply = 4;
  log.apply(c);
  CHECK(log.events().front().text == "Line 4. More.");
}
