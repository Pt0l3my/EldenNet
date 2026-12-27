// The player's addressee (NPC §9.2; O97, O164) and the box's picking row (NPC §5.1, O218 (g); proposal 0012 §3.5):
// the decision call for a line sent with no one named that two or more may answer, its labels, its pick, its deadline
// and the rows the box shows meanwhile. All data is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "en/core/addressee.hpp"
#include "rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
using proto::ConvState;

namespace {

const proto::DecisionCall& call_of(const proto::LlmRequest& r) { return std::get<proto::DecisionCall>(r.body); }

std::size_t decisions(const Rig& r) {
  std::size_t n = 0;
  for (const proto::LlmRequest& q : r.requests) n += q.kind() == proto::RequestKind::Decision ? 1 : 0;
  return n;
}

// The keeper at 2.5 m as the partner, and Wren at 6 m, both hearing the Tarnished, the slot usable.
Rig& two(Rig& r) {
  r.add(character(kWren, 4100, 6.0f, 40.0f));
  r.hears = std::vector<std::string>{"lantern_keeper", "wren"};
  r.decisions = true;
  r.open_box();
  return r;
}

}  // namespace

TEST_CASE("labelled: a name, whole words, case and accents aside, the longest first, is put to its label") {
  const std::vector<std::pair<std::string, std::string>> names = {{"Kalé", "A"}, {"Old Tam", "B"}, {"Tam", "C"}};
  CHECK(labelled("Tell kale and Old Tam I said so.", names) == "Tell A and B I said so.");
  CHECK(labelled("KALÉ's net, and tam's.", names) == "A's net, and C's.");
  CHECK(labelled("Tamsin and Kaleb are not here.", names) == "Tamsin and Kaleb are not here.");
  CHECK(labelled("Old  Tam", names) == "Old  C");  // two spaces: not the whole name
  CHECK(labelled("", names).empty());
  CHECK(labelled("Kalé", {}) == "Kalé");
  // B126: a hyphen as good as a space; a name of one letter, but not the end of "I'd".
  const std::vector<std::pair<std::string, std::string>> more = {{"D", "B"}, {"Jar Bairn", "C"}};
  CHECK(labelled("D, I'd ask Jar-Bairn, and you'd ask D's brother.", more) == "B, I'd ask C, and you'd ask B's brother.");
  CHECK(labelled("D'you know the road? I got a d for it.", more) == "D'you know the road? I got a d for it.");
  // What two of them would both answer to is nobody's; the rest of their names stays theirs.
  const std::vector<std::pair<std::string, std::string>> kin = {
      {"Ada Marsh", "A"}, {"Marsh", "A"}, {"Tom Marsh", "B"}, {"Marsh", "B"}, {"Marsh", "B"}};
  CHECK(labelled("Marsh, or Tom Marsh?", kin) == "Marsh, or B?");
}

TEST_CASE("called_by: every name of their road, and the words of a longer one, but no title and no short word") {
  const auto persona = [](std::string name, std::vector<std::string> later) {
    Persona p;
    p.display_name_fallback = std::move(name);
    p.stages.emplace_back();
    for (std::string& n : later) {
      p.stages.emplace_back();
      p.stages.back().name = std::move(n);
    }
    return p;
  };
  using Names = std::vector<std::string>;
  CHECK(called_by(persona("Oswin Tarrow", {}), "Oswin Tarrow") == Names{"Oswin", "Tarrow"});
  CHECK(called_by(persona("Tam", {}), "Old Ferryman Tam") == Names{"Tam"});  // the game's name gives no word
  CHECK(called_by(persona("Brother Edric", {}), "Brother Edric") == Names{"Edric"});
  CHECK(called_by(persona("Una Fell", {}), "Una Fell").empty());             // both words are too short
  CHECK(called_by(persona("the man by the well", {}), "Wren").size() == 1);  // the whole of it, and no word
  CHECK(called_by(persona("Wren", {"Isolde"}), "Wren") == Names{"Isolde"});
}

TEST_CASE("addressee_call: the target's key is the rule; names become labels; no template keeps the built-in layout") {
  AddresseeInput in;
  in.line = "Kalé, is the ferry running?";
  in.options = {{"A", "Old Tam", "A ferryman past his prime."}, {"B", "Kalé", ""}};
  in.target = "A";
  in.last = "Ask Kalé, not me.";
  const proto::DecisionCall call = addressee_call(in, {});
  CHECK(call.task == "player_addressee");
  CHECK(call.kind == proto::DecisionKind::Choice);
  CHECK(call.question == "Whom is the Tarnished speaking to?");
  CHECK(call.rule == "A");
  REQUIRE(call.options.size() == 2);
  CHECK(call.options[0].key == "A");
  CHECK(call.options[0].text == "A ferryman past his prime. (the one the Tarnished is speaking with)");
  CHECK(call.options[1].text == "(no summary)");
  REQUIRE(call.state.size() == 3);
  CHECK(call.state[0].text == "B, is the ferry running?");
  CHECK(call.state[1].text == "A");
  CHECK(call.state[2].text == "Ask B, not me.");
  CHECK(call.messages.empty());
  CHECK(call.slot == "decisions");
  // With the template: its messages, names never in them.
  const std::vector<ContentFile> files = {ContentFile{
      "prompts/decisions/20_addressee.j2",
      "[ system ]\nPick.\n[ user ]\n{{ target }} | {{ quote(line) }} | {% if has_last %}{{ last }}{% endif %} | "
      "{% for o in options %}{{ o.key }}{% if o.target %}*{% endif %} {% endfor %}| {{ join(keys, \",\") }}\n"}};
  const proto::DecisionCall t = addressee_call(in, files);
  REQUIRE(t.messages.size() == 2);
  REQUIRE_FALSE(t.messages[1].parts.empty());
  const std::string user = t.messages[1].parts[0].text;
  CHECK(user.find("B, is the ferry running?") != std::string::npos);
  CHECK(user.find("Ask B, not me.") != std::string::npos);
  CHECK(user.find("A* B") != std::string::npos);
  CHECK(user.find("A,B") != std::string::npos);
  CHECK(user.find("Kal") == std::string::npos);
  CHECK(user.find("Tam") == std::string::npos);
  // A template that does not render leaves the built-in layout.
  const std::vector<ContentFile> broken = {ContentFile{"prompts/decisions/20_addressee.j2", "{{ nowhere( }}"}};
  CHECK(addressee_call(in, broken).messages.empty());
}

TEST_CASE("one who may answer, the slot unusable or `@` the partner: no call, and the line goes to the partner at once") {
  SUBCASE("one who may answer") {
    Rig r;
    r.add(character(kWren, 4100, 6.0f, 40.0f));
    r.hears = std::vector<std::string>{"lantern_keeper"};
    r.decisions = true;
    r.open_box();
    r.say("Still burning?");
    CHECK(decisions(r) == 0);
    REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].persona == "lantern_keeper");
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].chosen == "alone");  // for the log
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].of == 1);
  }
  SUBCASE("the slot unusable") {
    Rig r;
    two(r);
    r.decisions = false;
    r.say("Still burning?");
    CHECK(decisions(r) == 0);
    REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].chosen == "no_model");
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].of == 2);
  }
  SUBCASE("`@` the partner") {
    Rig r;
    two(r);
    r.ui(proto::UiEvent{proto::UiEvent::Submit{"Still burning?", "lantern_keeper"}});
    CHECK(decisions(r) == 0);
    REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].chosen == "named");
  }
  SUBCASE("one beyond the talk key's 8 m") {
    Rig r;
    r.add(character(kWren, 4100, 9.0f, 40.0f));
    r.hears = std::vector<std::string>{"lantern_keeper", "wren"};
    r.decisions = true;
    r.open_box();
    r.say("Still burning?");
    CHECK(decisions(r) == 0);
    CHECK(r.of(Commit::Kind::PlayerSaid).size() == 1);
  }
}

TEST_CASE("two who may answer: one call, the box picking, and the partner's pick answers as before") {
  Rig r;
  two(r);
  r.say("Is the ford safe tonight, Wren?");
  REQUIRE(decisions(r) == 1);
  const proto::DecisionCall& call = call_of(*r.decision());
  CHECK(call.task == "player_addressee");
  REQUIRE(call.options.size() == 2);
  CHECK(call.rule == "A");  // the keeper, nearer, is A and the header's target
  CHECK(call.state[0].text == "Is the ford safe tonight, B?");
  CHECK(r.of(Commit::Kind::PlayerSaid).empty());  // nothing committed before the pick
  CHECK(r.conv.state() == ConvState::Awaiting);
  const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
  REQUIRE_FALSE(h.empty());
  CHECK(h.back().picking);
  CHECK(h.back().listener.empty());
  CHECK(h.back().text == "Is the ford safe tonight, Wren?");
  r.picked("A");
  CHECK(r.ended.empty());
  REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.of(Commit::Kind::PlayerSaid)[0].persona == "lantern_keeper");
  CHECK(r.requests.back().kind() == proto::RequestKind::Chat);
  CHECK_FALSE(r.last.ui.chat.history.back().picking);
  CHECK(r.last.ui.chat.history.back().listener == "Lantern-Keeper");
}

TEST_CASE("another's pick moves the box to them with the line, as `@` does; only the addressee answers") {
  Rig r;
  two(r);
  r.say("Will you mend my net?");
  r.picked("B");
  CHECK(r.ended == std::vector<EndReason>{EndReason::Retarget});
  CHECK(r.conv.partner() == "wren");
  CHECK(r.conv.box_open());
  CHECK(r.last.ui.chat.partner == "Wren");
  const auto said = r.of(Commit::Kind::PlayerSaid);
  REQUIRE(said.size() == 1);
  CHECK(said[0].persona == "wren");
  CHECK(said[0].text == "Will you mend my net?");
  CHECK(said[0].chosen == "model");  // kept while the box moved
  CHECK(said[0].of == 2);
  CHECK(decisions(r) == 1);  // the moved line is not decided again
  CHECK(r.last.ui.chat.history.back().listener == "Wren");
  CHECK_FALSE(r.last.ui.chat.history.back().picking);
}

TEST_CASE("another's pick, and they walk off before the page up ends: every line that never went is the old box's draft") {
  Rig r;
  two(r);
  r.say("Go on.");
  r.picked("A");
  r.delta("One. Two. ");
  REQUIRE(r.page().has_value());
  r.wait(250);
  r.say("Will you mend my net?");
  r.say("It is torn.");
  REQUIRE(r.conv.queued() == "It is torn.");
  r.picked("B");
  REQUIRE(r.ended.empty());  // the page up plays out first
  r.remove(kWren);
  r.hears = std::vector<std::string>{"lantern_keeper"};
  r.wait(8000);
  REQUIRE(r.ended == std::vector<EndReason>{EndReason::Retarget});
  r.open();
  REQUIRE(r.conv.partner() == "lantern_keeper");
  CHECK(r.last.ui.chat.draft == "Will you mend my net? It is torn.");
}

TEST_CASE("an error before the page up ends: a line named to another and what was sent since are the old box's draft") {
  Rig r;
  two(r);
  r.say("Go on.");
  r.picked("A");
  r.delta("One. Two. ");
  REQUIRE(r.page().has_value());
  r.ui(proto::UiEvent{proto::UiEvent::Submit{"Will you mend my net?", "wren"}});
  r.say("It is torn.");
  REQUIRE(r.ended.empty());  // the page up plays out first
  r.fault();
  REQUIRE(r.ended == std::vector<EndReason>{EndReason::Fault});
  CHECK_FALSE(r.conv.partner().has_value());  // nobody else's box opens after an error
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.partner() == "lantern_keeper");
  CHECK(r.last.ui.chat.draft == "Will you mend my net? It is torn.");
}

TEST_CASE("an error as a line or a closed box's text is taken: the words wait in that box, once") {
  Rig r;
  r.open_box();
  r.close(proto::CloseReason::Escape, "About that net");
  r.wait(3250);
  r.open();
  REQUIRE(r.last.ui.chat.draft == "About that net");
  const auto sent = proto::UiEvent{proto::UiEvent::Submit{"About that net"}};
  const auto shut = proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "About that net", ""}};
  std::string typed;
  SUBCASE("a line") {
    r.fault(&sent);
    typed = "today";
    r.close(proto::CloseReason::Shut, typed);  // the overlay gives back what was typed since
  }
  SUBCASE("a text") { r.fault(&shut); }
  SUBCASE("a line that had been taken") {
    r.say("Well?");
    r.say("About that net");  // it waits behind the reply that has not come
    REQUIRE(r.conv.queued() == "About that net");
    r.fault(&sent);
    r.close(proto::CloseReason::Shut);
  }
  CHECK_FALSE(r.conv.partner().has_value());
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.partner() == "lantern_keeper");
  CHECK(r.last.ui.chat.draft == "About that net" + (typed.empty() ? "" : " " + typed));
}

TEST_CASE("a line sent while a pick runs waits for it, though the page cut off comes down meanwhile") {
  Rig r;
  two(r);
  r.say("Go on.");
  r.picked("A");
  r.delta("One. Two. ");
  REQUIRE(r.page().has_value());
  r.wait(1500);
  r.say("Will you mend my net?");  // cuts the page off, which stays until it has shown 2 s
  r.say("It is torn.");
  REQUIRE(r.conv.queued() == "It is torn.");
  r.wait(1000);
  CHECK(r.conv.queued() == "It is torn.");  // and not a pick of its own in the place of the first
  r.picked("A");
  r.delta("Leave it here. ");
  r.finish();
  r.wait(8000);
  if (r.decision() != nullptr) r.picked("A");
  std::vector<std::string> said;
  for (const Commit& c : r.of(Commit::Kind::PlayerSaid)) said.push_back(c.text);
  CHECK(said == std::vector<std::string>{"Go on.", "Will you mend my net?", "It is torn."});
}

TEST_CASE("the box closed before it moved to another stays closed: they answer, and it never opens by itself") {
  for (const bool named : {true, false}) {
    for (const proto::CloseReason why : {proto::CloseReason::Escape, proto::CloseReason::FocusLost}) {
      CAPTURE(named);
      CAPTURE(why == proto::CloseReason::Escape);
      Rig r;
      two(r);
      r.say("Go on.");
      r.picked("A");
      r.delta("One. Two. ");
      REQUIRE(r.page().has_value());
      r.ui(proto::UiEvent{proto::UiEvent::Submit{"Will you mend my net?", named ? "wren" : ""}});
      if (!named) {
        r.say("It is torn.");  // waits behind the pick, which goes to another
        r.picked("B");
      }
      REQUIRE(r.conv.partner() == "lantern_keeper");  // the page up plays out first
      r.close(why, "And");
      r.wait(3500);
      REQUIRE(r.conv.partner() == "wren");
      CHECK_FALSE(r.conv.box_open());
      CHECK(r.of(Commit::Kind::PlayerSaid).back().text == "Will you mend my net?");
      r.delta("I will. ");
      r.finish();
      r.wait(500);
      REQUIRE(r.page().has_value());
      CHECK(r.page()->text == "I will.");
      r.wait(8000);
      // Esc ends the talk once the answer has had its time, as with one partner; the game behind a window doesn't.
      CHECK((r.conv.state() == ConvState::Closed) == (why == proto::CloseReason::Escape));
      CHECK_FALSE(r.conv.box_open());
      r.remove(kKeeper);
      r.find(kWren)->dist_m = 2.0f;
      r.find(kWren)->bearing_deg = 5.0f;
      r.wait(4000);
      r.open();  // what waited is in the box that the player opens
      REQUIRE(r.conv.partner() == "wren");
      CHECK(r.last.ui.chat.draft == (named ? "" : "It is torn."));
    }
  }
}

TEST_CASE("a line sent while the box moves to another waits in their box") {
  Rig r;
  two(r);
  r.say("Go on.");
  r.picked("A");
  r.delta("One. Two. ");
  REQUIRE(r.page().has_value());
  SUBCASE("behind the one that moves it") {
    r.ui(proto::UiEvent{proto::UiEvent::Submit{"Will you mend my net?", "wren"}});
    REQUIRE(r.conv.partner() == "lantern_keeper");  // the page up plays out first
    r.say("It is torn.");
    r.say("Badly.");
    r.wait(3500);
    REQUIRE(r.conv.partner() == "wren");
    CHECK(r.of(Commit::Kind::PlayerSaid).back().text == "Will you mend my net?");
    CHECK(r.last.ui.chat.draft == "It is torn. Badly.");
  }
  SUBCASE("and one whose pick was still to come, before it") {
    r.say("Is it far?");
    REQUIRE(r.decision() != nullptr);
    r.ui(proto::UiEvent{proto::UiEvent::Submit{"Will you mend my net?", "wren"}});
    r.say("It is torn.");
    r.picked("B");  // to the same one: the line with `@` goes all the same
    r.wait(3500);
    REQUIRE(r.conv.partner() == "wren");
    CHECK(r.of(Commit::Kind::PlayerSaid).back().text == "Will you mend my net?");
    CHECK(r.last.ui.chat.draft == "Is it far? It is torn.");
  }
}

TEST_CASE("a text left with somebody outlives a line named to them with `@` in another's box") {
  Rig r;
  r.observer = true;
  r.add(character(kWren, 4100, 2.0f, 5.0f));
  r.keeper(9.0f, 60.0f);
  r.hears = std::vector<std::string>{"lantern_keeper", "wren"};
  r.open_box();
  REQUIRE(r.conv.partner() == "wren");
  r.close(proto::CloseReason::Escape, "About that net");
  r.find(kWren)->dist_m = 9.0f;
  r.find(kWren)->bearing_deg = 60.0f;
  r.keeper(2.5f);
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.partner() == "lantern_keeper");
  r.ui(proto::UiEvent{proto::UiEvent::Submit{"Will you mend my net?", "wren"}});
  REQUIRE(r.conv.partner() == "wren");
  CHECK(r.last.ui.chat.draft.empty());  // the box is the line's
  r.delta("For a price. ");
  r.finish();
  r.wait(6000);
  r.close(proto::CloseReason::Escape);
  REQUIRE(r.conv.state() == ConvState::Closed);
  r.keeper(9.0f, 60.0f);
  r.find(kWren)->dist_m = 2.0f;
  r.find(kWren)->bearing_deg = 5.0f;
  r.wait(3250);
  r.open();
  REQUIRE(r.conv.partner() == "wren");
  CHECK(r.last.ui.chat.draft == "About that net");
}

TEST_CASE("a box that goes with its line stays gone when the line moves to another, picked or named with `@`") {
  Rig r;
  two(r);
  SUBCASE("picked") {
    r.send("Will you mend my net?");
    CHECK_FALSE(r.conv.box_open());
    r.picked("B");
  }
  SUBCASE("named") { r.send("Will you mend my net?", "wren"); }
  CHECK(r.ended == std::vector<EndReason>{EndReason::Retarget});
  CHECK(r.conv.partner() == "wren");
  CHECK_FALSE(r.conv.box_open());
  const auto said = r.of(Commit::Kind::PlayerSaid);
  REQUIRE(said.size() == 1);
  CHECK(said[0].persona == "wren");
  r.open();  // the keeper is still the nearest, as when the line went: the key goes on with the talk there is
  CHECK(r.last.key->what == "again");
  CHECK(r.conv.box_open());
  CHECK(r.conv.partner() == "wren");
}

TEST_CASE("a box that went with its line: another aim than the one it went with speaks to them") {
  Rig r;
  two(r);
  r.send("Stay well.", "lantern_keeper");
  r.delta("And you. ");
  r.finish();
  r.wait(10000);
  REQUIRE(r.conv.partner() == "lantern_keeper");
  r.keeper(7.5f);  // the Tarnished has walked over to the other
  for (proto::Chr& c : r.snap.chars) {
    if (c.handle == kWren) c.dist_m = 1.5f, c.bearing_deg = 0.0f;
  }
  r.wait(3250);  // and stood there long enough for a greeting of the game's own
  r.open();
  CHECK(r.ended == std::vector<EndReason>{EndReason::Retarget});
  CHECK(r.conv.partner() == "wren");
  CHECK(r.conv.box_open());
}

TEST_CASE("the picking row is timed at the send, and the picked line keeps that time, moved or not (Grace's GR52)") {
  Rig r;
  two(r);
  r.snap.clock = proto::Clock{18, 30};
  r.wait(250);
  r.say("Is the ford safe tonight?");
  REQUIRE(r.last.ui.chat.history.back().picking);
  CHECK(r.last.ui.chat.history.back().time == proto::Clock{18, 30});
  r.snap.clock = proto::Clock{18, 31};
  r.wait(250);  // the clock moves while the pick runs
  CHECK(r.last.ui.chat.history.back().time == proto::Clock{18, 30});
  SUBCASE("the partner's pick") { r.picked("A"); }
  SUBCASE("another's pick moves the line") {
    r.picked("B");
    CHECK(r.conv.partner() == "wren");
  }
  const proto::HistoryLine& line = r.last.ui.chat.history.back();
  CHECK_FALSE(line.picking);
  CHECK(line.text == "Is the ford safe tonight?");
  CHECK(line.time == proto::Clock{18, 30});  // the send's, not the clock's at the pick
}

TEST_CASE("late, a miss or a key never offered: the header's target answers, and a late call is cancelled") {
  SUBCASE("the deadline") {
    Rig r;
    two(r);
    r.say("Still burning?");
    const proto::RequestId id = r.decision()->id;
    r.wait(1400);
    CHECK(r.of(Commit::Kind::PlayerSaid).empty());
    r.wait(200);
    REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].persona == "lantern_keeper");
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].chosen == "late");
    CHECK(std::find(r.cancels.begin(), r.cancels.end(), id) != r.cancels.end());
    r.picked("B");  // the late pick's end changes nothing
    CHECK(r.ended.empty());
    CHECK(r.conv.partner() == "lantern_keeper");
  }
  SUBCASE("a key never offered") {
    Rig r;
    two(r);
    r.say("Still burning?");
    r.picked("Z");
    CHECK(r.ended.empty());
    CHECK(r.of(Commit::Kind::PlayerSaid).size() == 1);
  }
  SUBCASE("the other gone from hearing before the pick") {
    Rig r;
    two(r);
    r.say("Still burning?");
    r.hears = std::vector<std::string>{"lantern_keeper"};
    r.snapshot();
    r.picked("B");
    CHECK(r.ended.empty());
    REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
    CHECK(r.of(Commit::Kind::PlayerSaid)[0].persona == "lantern_keeper");
  }
}

TEST_CASE("a gate closed on a gap alone while the box picks: the call is cancelled, and the header's target answers at "
          "the reopening (S14.1.q)") {
  Rig r;
  two(r);
  r.say("Still burning?");
  const proto::RequestId id = r.decision()->id;
  r.dormant = true;
  r.gap_hold = true;
  r.wait(250);
  CHECK(std::find(r.cancels.begin(), r.cancels.end(), id) != r.cancels.end());
  CHECK(r.conv.state() == ConvState::Held);
  CHECK(r.of(Commit::Kind::PlayerSaid).empty());
  // The line stays in sight meanwhile, as one that waits for the target.
  const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
  REQUIRE_FALSE(h.empty());
  CHECK(h.back().text == "Still burning?");
  CHECK(h.back().waiting);
  CHECK_FALSE(h.back().picking);
  CHECK(h.back().listener == r.last.ui.chat.partner);
  CHECK(h.back().time.has_value());
  r.picked("B");  // a pick that comes back after the cancel changes nothing
  CHECK(r.of(Commit::Kind::PlayerSaid).empty());
  r.wait(3000);
  r.dormant = false;
  r.gap_hold = false;
  r.wait(250);
  CHECK(r.ended.empty());
  REQUIRE(r.of(Commit::Kind::PlayerSaid).size() == 1);
  CHECK(r.of(Commit::Kind::PlayerSaid)[0].persona == "lantern_keeper");
  CHECK(std::count_if(h.begin(), h.end(), [](const auto& l) { return l.text == "Still burning?"; }) == 1);
  CHECK_FALSE(h.back().waiting);
  CHECK(r.requests.back().kind() == proto::RequestKind::Chat);
  CHECK(decisions(r) == 1);  // asked once; the reopening does not pick again
}

TEST_CASE("each decision call is noted for the Requests page and its end kept for its row, late or not, once") {
  // ARCH §11.8: one row per call, in the record and in the playthrough's `decisions` table.
  const auto noted = [](const Rig& r, proto::RequestId id) {
    return std::count_if(r.notes.begin(), r.notes.end(), [&](const CallNote& n) {
      return n.what == CallNote::What::Decision && n.request == id && n.slot == "decisions" && n.speaker.empty() &&
             n.text.empty();
    });
  };
  SUBCASE("picked in time") {
    Rig r;
    two(r);
    r.say("Is the ford safe tonight, Wren?");
    const proto::RequestId id = r.decision()->id;
    CHECK(noted(r, id) == 1);
    CHECK(r.decided.empty());
    r.picked("B");
    REQUIRE(r.decided.size() == 1);
    CHECK(r.decided[0].key == "B");
    r.picked("B");  // the same end again: no second row
    CHECK(r.decided.size() == 1);
  }
  SUBCASE("late: cancelled at the deadline, its end still kept") {
    Rig r;
    two(r);
    r.say("Still burning?");
    const proto::RequestId id = r.decision()->id;
    r.wait(1600);
    CHECK(std::find(r.cancels.begin(), r.cancels.end(), id) != r.cancels.end());
    CHECK(r.decided.empty());
    r.picked("A");
    REQUIRE(r.decided.size() == 1);
  }
  SUBCASE("ended while picking: the call's end is kept after the box closed") {
    Rig r;
    two(r);
    r.say("Still burning?");
    r.close(proto::CloseReason::Escape);
    REQUIRE(r.conv.state() == ConvState::Closed);
    r.picked("A");
    CHECK(r.decided.size() == 1);
  }
  SUBCASE("a chat request's end is never a decision's") {
    Rig r;
    two(r);
    r.ui(proto::UiEvent{proto::UiEvent::Submit{"Still burning?", "lantern_keeper"}});
    CHECK(r.decision() == nullptr);
    r.finish();
    CHECK(r.decided.empty());
    CHECK(std::none_of(r.notes.begin(), r.notes.end(),
                       [](const CallNote& n) { return n.what == CallNote::What::Decision; }));
  }
}

TEST_CASE("a line sent while the pick runs waits, unnamed, and is picked for when it goes; closing keeps the line") {
  SUBCASE("queued behind the pick") {
    Rig r;
    two(r);
    r.say("First.");
    r.say("Second.");
    CHECK(decisions(r) == 1);
    const std::vector<proto::HistoryLine>& h = r.last.ui.chat.history;
    REQUIRE(h.size() >= 2);
    CHECK(h[h.size() - 2].picking);
    CHECK(h.back().waiting);
    CHECK_FALSE(h.back().to.has_value());  // no listener until its own pick
    r.picked("B");  // the first moves the box; the second comes back in the new box's input
    CHECK(r.conv.partner() == "wren");
    CHECK(r.last.ui.chat.draft == "Second.");
    CHECK(r.of(Commit::Kind::PlayerSaid).size() == 1);
  }
  SUBCASE("closed while picking") {
    Rig r;
    two(r);
    r.say("Never mind.");
    const proto::RequestId id = r.decision()->id;
    r.close(proto::CloseReason::Escape);
    CHECK(r.conv.state() == ConvState::Closed);
    CHECK(std::find(r.cancels.begin(), r.cancels.end(), id) != r.cancels.end());
    CHECK(r.of(Commit::Kind::PlayerSaid).empty());
    r.wait(500);
    r.open();
    CHECK(r.last.ui.chat.draft == "Never mind.");
  }
  SUBCASE("closed while picking, with a second line behind the first and a third half typed") {
    Rig r;
    two(r);
    r.say("Never mind.");
    r.say("Or do.");
    r.close(proto::CloseReason::Escape, "Well");
    CHECK(r.conv.state() == ConvState::Closed);
    CHECK(r.of(Commit::Kind::PlayerSaid).empty());
    r.wait(500);
    r.open();
    CHECK(r.last.ui.chat.draft == "Never mind. Or do. Well");
    r.close(proto::CloseReason::FocusLost, "Never mind. Or do. Well");  // the box's own now: not put before itself
    r.open();
    CHECK(r.last.ui.chat.draft == "Never mind. Or do. Well");
  }
}

TEST_CASE("the shipped template renders: names never in it, each label once as an option, the target marked") {
  const std::vector<ContentFile> files = builtin_content();
  const bool shipped = std::any_of(files.begin(), files.end(),
                                   [](const ContentFile& f) { return f.path == kAddresseeTemplate; });
  REQUIRE(shipped);
  AddresseeInput in;
  in.line = "Old Tam, will the ferry run?";
  in.options = {{"A", "Old Tam", "A ferryman past his prime."}, {"B", "Kalé", "A weaver who keeps to herself."}};
  in.target = "B";
  in.last = "The river is high.";
  const proto::DecisionCall call = addressee_call(in, files);
  REQUIRE(call.messages.size() == 2);
  CHECK(call.messages[0].role == proto::Role::System);
  std::string user;
  for (const proto::Part& p : call.messages[1].parts) user += p.text;
  CHECK(user.find("A, will the ferry run?") != std::string::npos);
  CHECK(user.find("The river is high.") != std::string::npos);
  CHECK(user.find("B: \"A weaver who keeps to herself.\" (the one the Tarnished is speaking with)") != std::string::npos);
  CHECK(user.find("Answer with one label: A, B.") != std::string::npos);
  CHECK(user.find("Tam") == std::string::npos);
  CHECK(user.find("Kal") == std::string::npos);
  CHECK(user.find("{{") == std::string::npos);
}
