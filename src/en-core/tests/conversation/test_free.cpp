// The chat box with nobody in it (O255; the owner, 2026-12-25): the talk key opens it with no one near, and whom the line
// is for is settled once it is sent, among those who hear it then, by the signs SkyrimNet's selector reads. All data is
// invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
using proto::ConvState;

namespace {

const proto::DecisionCall& call_of(const proto::LlmRequest& r) { return std::get<proto::DecisionCall>(r.body); }

std::string state_of(const proto::DecisionCall& c, const std::string& key) {
  for (const proto::DecisionRecord& s : c.state) {
    if (s.name == key) return s.text;
  }
  return {};
}

// Nobody within the talk key's reach: the keeper stands `m` off, behind the Tarnished; `hears`: whom a voice reaches.
Rig& alone(Rig& r, float m, std::vector<std::string> hears) {
  r.keeper(m, 170.0f);
  r.hears = std::move(hears);
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.box_open());
  REQUIRE(r.last.key);
  REQUIRE(r.last.key->what == "free");
  return r;
}

}  // namespace

TEST_CASE("nobody hears: the box opens all the same, and a line sent comes back to it with a word why") {
  Rig r;
  alone(r, 30.0f, {});
  const proto::ChatBox box = r.last.ui.chat;
  CHECK(box.view == proto::BoxView::Open);
  CHECK(box.state == ConvState::Open);
  CHECK(box.partner.empty());
  CHECK(box.heard_by.empty());
  CHECK(box.conv != 0);
  CHECK(r.conv.state() == ConvState::Open);
  CHECK_FALSE(r.conv.partner().has_value());
  CHECK(r.commits.empty());
  r.open();
  CHECK(r.last.key->what == "again");
  r.send("Is anyone there?");
  CHECK(r.conv.box_open());  // it stays, with the line
  CHECK(r.last.ui.chat.conv == box.conv);
  CHECK(r.last.ui.chat.returned == box.returned + 1);
  CHECK(r.last.ui.chat.returned_text == "Is anyone there?");
  CHECK(r.last.ui.chat.returned_note == "No one is near enough to hear you.");
  CHECK(r.requests.empty());
  CHECK(r.commits.empty());
  // Closed with it, the text is there at the next opening, with nobody in it or with somebody.
  r.close(proto::CloseReason::Escape, "Is anyone there?");
  CHECK(r.conv.state() == ConvState::Closed);
  r.open();
  CHECK(r.last.ui.chat.draft == "Is anyone there?");
  r.close(proto::CloseReason::Escape, "Is anyone there?");
  r.keeper(2.5f);
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.partner() == "lantern_keeper");
  CHECK(r.last.ui.chat.draft == "Is anyone there?");
  r.close(proto::CloseReason::Escape, "");
  r.keeper(30.0f);
  r.wait(500);
  r.open();
  CHECK(r.last.ui.chat.draft.empty());  // theirs since
}

TEST_CASE("one in hearing, past the talk key's reach: the line is theirs, the conversation begins in the same box") {
  Rig r;
  r.observer = true;
  alone(r, 14.0f, {"lantern_keeper"});
  CHECK(r.last.ui.chat.partner.empty());
  CHECK(r.last.ui.chat.heard_by == std::vector<std::string>{"Lantern-Keeper"});
  const proto::ConvId id = r.last.ui.chat.conv;
  r.say("Still burning?");
  CHECK(r.conv.partner() == "lantern_keeper");
  CHECK(r.conv.box_open());
  CHECK(r.last.ui.chat.conv == id);
  CHECK(r.last.ui.chat.partner == "Lantern-Keeper");
  CHECK(r.of(Commit::Kind::Started).size() == 1);
  REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.of(Commit::Kind::PlayerSaid)[0].text == "Still burning?");
  REQUIRE(r.requests.size() == 1);
  CHECK(r.requests[0].kind() == proto::RequestKind::Chat);
  // They were spoken to from there: it is no walking away until the Tarnished goes farther.
  r.wait(3000);
  CHECK(r.ended.empty());
  r.keeper(19.0f);
  r.wait(3000);
  CHECK(r.ended == std::vector<EndReason>{EndReason::WalkedAway});
}

TEST_CASE("one in hearing whom no observer watches: past reach no greeting of the game's is waited out") {
  Rig r;
  REQUIRE_FALSE(r.observer);
  alone(r, 14.0f, {"lantern_keeper"});
  r.say("Still burning?");
  CHECK(r.conv.partner() == "lantern_keeper");
  REQUIRE(r.requests.size() == 1);
}

TEST_CASE("a box that goes with its line goes for one it finds, and the subtitles answer") {
  Rig r;
  r.observer = true;
  alone(r, 14.0f, {"lantern_keeper"});
  r.send("Still burning?");
  CHECK_FALSE(r.conv.box_open());
  CHECK(r.conv.partner() == "lantern_keeper");
  r.delta("Aye, still. ");
  r.finish();
  REQUIRE(r.page().has_value());
  CHECK(r.page()->speaker == "Lantern-Keeper");
}

TEST_CASE("two or more in hearing: the decision has the signs, the one looked at first, and the pick answers") {
  Rig r;
  r.observer = true;
  r.decisions = true;
  r.add(character(kWren, 4100, 12.0f, 8.0f));  // ahead of the Tarnished
  alone(r, 10.0f, {"lantern_keeper", "wren"});  // nearer, and behind
  r.say("Is the ford safe?");
  REQUIRE(r.decision() != nullptr);
  const proto::DecisionCall& call = call_of(*r.decision());
  REQUIRE(call.options.size() == 2);
  CHECK(call.rule == "B");
  CHECK(state_of(call, "the Tarnished is speaking with") == "no one yet");
  CHECK(state_of(call, "the Tarnished looks at") == "B");
  CHECK(call.options[0].text.find("10 m away") != std::string::npos);
  CHECK(call.options[1].text.find("the one the Tarnished looks at; 12 m away") != std::string::npos);
  CHECK(r.of(Commit::Kind::PlayerSaid).empty());
  r.picked("A");
  REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.of(Commit::Kind::PlayerSaid)[0].persona == "lantern_keeper");
  CHECK(r.conv.partner() == "lantern_keeper");
}

TEST_CASE("with no decision to be had: the one looked at, else the one parted from last, else the nearest") {
  Rig r;
  r.observer = true;
  r.add(character(kWren, 4100, 12.0f, 120.0f));
  SUBCASE("the nearest") {
    alone(r, 10.0f, {"lantern_keeper", "wren"});
    r.say("Good evening.");
    CHECK(r.conv.partner() == "lantern_keeper");
  }
  SUBCASE("the one looked at") {
    r.find(kWren)->bearing_deg = 10.0f;
    alone(r, 10.0f, {"lantern_keeper", "wren"});
    r.say("Good evening.");
    CHECK(r.conv.partner() == "wren");
  }
  SUBCASE("the one parted from last") {
    r.hears = std::vector<std::string>{"wren", "lantern_keeper"};
    r.keeper(10.0f, 170.0f);
    r.find(kWren)->dist_m = 3.0f;
    r.wait(3250);
    r.open();
    REQUIRE(r.conv.partner() == "wren");
    r.say("Good evening.");
    r.delta("And to you. ");
    r.finish();
    r.wait(6000);
    r.close(proto::CloseReason::Escape);
    REQUIRE(r.conv.state() == ConvState::Closed);
    r.find(kWren)->dist_m = 12.0f;
    r.wait(1000);
    r.open();
    REQUIRE(r.last.key->what == "free");
    r.say("One thing more.");
    CHECK(r.conv.partner() == "wren");
  }
}

TEST_CASE("`@` names one who hears, and gives the line back for one who does not") {
  Rig r;
  r.observer = true;
  r.decisions = true;
  r.add(character(kWren, 4100, 12.0f, 120.0f));
  alone(r, 10.0f, {"lantern_keeper", "wren"});
  SUBCASE("hears") {
    r.ui(proto::UiEvent{proto::UiEvent::Submit{"Good evening.", "wren"}});
    CHECK(r.conv.partner() == "wren");
    CHECK(r.decision() == nullptr);
  }
  SUBCASE("does not") {
    r.hears = std::vector<std::string>{"lantern_keeper"};
    r.ui(proto::UiEvent{proto::UiEvent::Submit{"Good evening.", "wren"}});
    CHECK_FALSE(r.conv.partner().has_value());
    CHECK(r.conv.box_open());
    CHECK(r.last.ui.chat.returned_text == "@Wren Good evening.");
  }
}

TEST_CASE("danger, a load and the game's own talk close it, with what was typed kept; danger never opens it") {
  Rig r;
  r.observer = true;
  alone(r, 30.0f, {});
  const auto kept = [&] {
    CHECK_FALSE(r.conv.box_open());
    CHECK(r.conv.state() == ConvState::Closed);
    r.close(proto::CloseReason::Shut, "Where am I");
  };
  SUBCASE("danger") {
    proto::Chr wolf = character(kWolf, 5000, 6.0f);
    wolf.team = 6;
    wolf.last_hit_by = kPlayer;
    r.add(wolf);
    r.combat = true;
    r.wait(250);
    kept();
    CHECK(r.toasted("The moment has passed."));
    r.wait(250);
    r.open();
    CHECK_FALSE(r.conv.box_open());
    CHECK(r.toasted("Not now: danger is near."));
    r.remove(kWolf);
    r.combat = false;
  }
  SUBCASE("a load") {
    r.loading = true;
    r.wait(250);
    kept();
    r.loading = false;
  }
  SUBCASE("idle") {
    r.wait(120500);
    kept();
  }
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.box_open());
  CHECK(r.last.ui.chat.draft == "Where am I");
}

TEST_CASE("a line sent while the gate is closed on a gap waits for it, as in an open talk") {
  Rig r;
  r.observer = true;
  alone(r, 14.0f, {"lantern_keeper"});
  r.gap_hold = true;
  r.dormant = true;
  r.wait(250);
  REQUIRE(r.conv.box_open());
  r.say("Still burning?");
  CHECK(r.requests.empty());
  CHECK(r.conv.queued() == "Still burning?");
  r.gap_hold = false;
  r.dormant = false;
  r.wait(500);
  REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.requests.size() == 1);
}

TEST_CASE("no model is ready: the key says so instead of nothing") {
  Rig r;
  r.keeper(30.0f);
  r.speech = false;
  r.wait(3250);
  r.open();
  CHECK_FALSE(r.conv.box_open());
  CHECK(r.last.key->what == "not_active");
  CHECK(r.toasted("No answer: no model is ready"));
}

TEST_CASE("a line that never went, with the box gone, is said to wait in the box") {
  Rig r;
  r.observer = true;
  r.hears = std::vector<std::string>{"lantern_keeper"};
  r.open_box();
  r.send("Still burning?");
  r.send("Answer me.");
  r.open();
  r.send("Well?");  // waits behind the reply that has not come
  REQUIRE(r.conv.queued().has_value());
  r.keeper(40.0f);
  r.wait(3000);
  REQUIRE(r.ended == std::vector<EndReason>{EndReason::WalkedAway});
  CHECK(r.toasted("Not sent: your line waits in the chat box."));
  r.keeper(2.5f);
  r.wait(3250);
  r.open();
  CHECK(r.last.ui.chat.draft == "Well?");
}

TEST_CASE("a text left with somebody outlives a line they answer from the box with nobody in it") {
  Rig r;
  r.observer = true;
  r.open_box();
  r.close(proto::CloseReason::Escape, "About  that lantern");
  alone(r, 14.0f, {"lantern_keeper"});
  CHECK(r.last.ui.chat.draft.empty());  // theirs, not anybody's
  SUBCASE("the box gone with the line") { r.send("Still burning?"); }
  SUBCASE("the box closed after it") {
    r.say("Still burning?");
    r.delta("Aye, still. ");
    r.finish();
    r.wait(6000);
    r.close(proto::CloseReason::Escape);
  }
  SUBCASE("another line sent in it, and words typed after that") {
    r.say("Still burning?");
    r.delta("Aye, still. ");
    r.finish();
    r.wait(6000);
    r.say("All night?");
    r.close(proto::CloseReason::FocusLost, "And who");
  }
  const bool typed = r.of(Commit::Kind::PlayerSaid).size() == 2;
  r.keeper(40.0f);
  r.wait(3000);
  REQUIRE(r.conv.state() == ConvState::Closed);
  CHECK_FALSE(r.toasted("Not sent: your line waits in the chat box."));  // that is for a line that was sent
  r.keeper(2.5f);
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.partner() == "lantern_keeper");
  CHECK(r.last.ui.chat.draft == (typed ? "About that lantern And who" : "About that lantern"));
}

TEST_CASE("the box with nobody in it closes after two minutes, and never under the player's hands") {
  Rig r;
  alone(r, 30.0f, {});
  for (int i = 0; i < 3; ++i) {
    r.wait(100000);
    REQUIRE(r.conv.box_open());
    r.ui(proto::UiEvent{proto::UiEvent::Typing{}});
  }
  r.wait(121000);
  CHECK_FALSE(r.conv.box_open());
}
