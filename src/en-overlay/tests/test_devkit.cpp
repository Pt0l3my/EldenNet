// Tools › Devkit (devkit.hpp; proposal 0013 §13): the page's words for each way the reader can stand, the agreement
// without which nothing starts, and that the game's own pages have none of it.
#include <doctest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "devkit_fixture.hpp"
#include "en/overlay/space.hpp"

using namespace en::overlay;
using nlohmann::json;
using en::overlay::test::devkit_fixture;
using State = DevkitFacts::State;
using Why = DevkitFacts::Why;

namespace {

std::string sub(std::string_view topic, std::string_view t = "sub") {
  return json{{"v", 1}, {"t", t}, {"space", "eldennet"}, {"topic", topic}}.dump();
}
std::string cmd(std::string_view name, json args) {
  return json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 7}, {"name", name}, {"args", std::move(args)}}.dump();
}
json row(const json& body, std::string_view label) {
  for (const json& c : body["checks"]) {
    if (c["label"] == json(label)) return c;
  }
  return {};
}
json item(const json& body, std::string_view label) {
  for (const json& c : body["items"]) {
    if (c["label"] == json(label)) return c["value"];
  }
  return {};
}

struct Page {
  Space space{settings_description()};
  DevkitFacts devkit = devkit_fixture();
  SpaceFacts facts;
  Page() {
    space.set_value("debug.panel", true);
    facts.devkit = &devkit;
  }
  json send(std::string_view name, json args) { return json::parse(space.command(cmd(name, std::move(args)), facts)); }
  std::vector<std::string> frames(std::uint64_t now) {
    std::vector<std::string> out;
    space.collect(facts, now, out);
    return out;
  }
};

}  // namespace

TEST_CASE("devkit: nothing is said or done before the player agrees to Safe use, and it can be taken back") {
  Page p;
  CHECK_FALSE(p.space.devkit_allowed());
  CHECK_FALSE(p.space.devkit_open());
  json b = p.space.body(kDevkitTopic, p.facts);
  CHECK(b["agreed"] == false);
  CHECK(b["checks"].empty());
  CHECK(b["items"].empty());
  CHECK(b["sentence"].get<std::string>().find("Nothing has been read") == 0);
  json a = p.send(kDevkitCheck, json::object());
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("Safe use") != std::string::npos);
  CHECK_FALSE(p.space.take_devkit_check());

  CHECK(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  CHECK(p.space.devkit_allowed());
  CHECK(p.space.body(kDevkitTopic, p.facts)["agreed"] == true);
  CHECK(p.send(kDevkitCheck, json::object())["ok"] == true);
  CHECK(p.space.take_devkit_check());
  CHECK_FALSE(p.space.take_devkit_check());

  CHECK(p.send(kDevkitCheck, json::object())["ok"] == true);
  CHECK(p.send(kDevkitAgree, {{"on", false}})["ok"] == true);
  CHECK_FALSE(p.space.devkit_allowed());
  CHECK_FALSE(p.space.take_devkit_check());
  for (const json& args : {json::object(), json{{"on", 1}}, json("on")}) {
    CHECK(p.send(kDevkitAgree, args)["error"] == "invalid_value");
  }
  // The log names the command and which way it went.
  const auto notes = p.space.take_notes();
  CHECK(notes.front().topic == kDevkitCheck);
  CHECK(notes.front().result == "not_now");
}

TEST_CASE("devkit: only while Developer views are on, and never in the game") {
  Page p;
  CHECK(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  p.space.watched(sub(kDevkitTopic));
  CHECK(p.space.devkit_open());
  std::vector<std::string> out = p.frames(1'000);
  REQUIRE(out.size() == 1);
  CHECK(json::parse(out[0])["body"]["agreed"] == true);
  CHECK(p.frames(1'010).empty());
  p.space.set_value("debug.panel", false);  // what was shown is taken back, and the reader may run no more
  out = p.frames(1'020);
  REQUIRE(out.size() == 1);
  CHECK(json::parse(out[0])["body"].empty());
  CHECK_FALSE(p.space.devkit_allowed());
  CHECK(p.send(kDevkitCheck, json::object())["error"] == "not_now");
  CHECK(p.send(kDevkitAgree, {{"on", true}})["error"] == "not_now");
  p.space.unwatched(sub(kDevkitTopic, "unsub"));
  CHECK_FALSE(p.space.devkit_open());

  Page game;
  game.facts.devkit = nullptr;
  CHECK(game.space.body(kDevkitTopic, game.facts).empty());
  CHECK(game.send(kDevkitAgree, {{"on", true}})["error"] == "not_now");
  CHECK_FALSE(game.space.devkit_allowed());
}

TEST_CASE("devkit: the self-test in words") {
  DevkitFacts f = devkit_fixture();
  json b = devkit_body(f, true);
  CHECK(b["sentence"] == "The devkit can read your copy of the game.");
  CHECK(b["checks"].size() == 2 + kDevkitParts);
  for (const json& c : b["checks"]) CHECK(c["state"] == "pass");
  CHECK(row(b, "The game's archives")["detail"] == "All 9 opened.");
  CHECK(item(b, "Elden Ring") == "3.14.15.0");
  CHECK(item(b, "Checked in") == "0.4 s");
  CHECK(item(b, "Can the devkit change a file?").get<std::string>().find("No:") == 0);

  f.usable = 7;
  f.oodle = DevkitFault::NoOodle;
  f.lowered = false;
  f.parts[static_cast<std::size_t>(DevkitPart::Model)] = DevkitFault::Damaged;
  b = devkit_body(f, true);
  CHECK(b["sentence"].get<std::string>().find("only a part") != std::string::npos);
  CHECK(row(b, "The game's archives")["state"] == "fail");
  CHECK(row(b, "The game's archives")["detail"] == "7 of 9 opened.");
  CHECK(row(b, "The game's own unpacker")["detail"] == "Not found in the game's folder.");
  CHECK(row(b, "A model")["state"] == "fail");
  CHECK(row(b, "A model")["detail"].get<std::string>().find("Steam") != std::string::npos);
  CHECK(item(b, "Can the devkit change a file?").get<std::string>().find("did not let it") != std::string::npos);

  f.checked = false;
  f.checking = true;
  b = devkit_body(f, true);
  CHECK(b["sentence"] == "Checking your game's files.");
  CHECK(row(b, "A model")["state"] == "wait");
  CHECK(item(b, "Checked in").is_null());
  f.version.reset();
  CHECK(item(devkit_body(f, true), "Elden Ring").is_null());
}

TEST_CASE("devkit: every way it can stand has words of its own, and every fault") {
  std::set<std::string> said;
  DevkitFacts f;
  for (const State s : {State::Closed, State::Opening}) {
    f.state = s;
    CHECK(devkit_body(f, true)["sentence"] == "Opening your game's files.");
  }
  f.state = State::Stopped;
  for (const Why w : {Why::NoProgram, Why::NoStart, Why::NoGame, Why::Release, Why::NoAnswer, Why::Ended}) {
    f.why = w;
    const json b = devkit_body(f, true);
    CHECK(b["checks"].empty());
    CHECK(said.insert(b["sentence"].get<std::string>()).second);
  }
  f.why = Why::Broken;
  CHECK(said.contains(devkit_body(f, true)["sentence"].get<std::string>()));  // as one that ended by itself
  f.why = Why::NoGame;
  f.game = DevkitFault::Busy;
  CHECK(devkit_body(f, true)["sentence"].get<std::string>().find("Another program") != std::string::npos);
  f = devkit_fixture();
  for (int i = 1; i <= static_cast<int>(DevkitFault::Failed); ++i) {
    f.parts[0] = static_cast<DevkitFault>(i);
    const json c = devkit_body(f, true)["checks"][2];
    CHECK(c["state"] == "fail");
    CHECK_FALSE(c["detail"].get<std::string>().empty());
  }
}

TEST_CASE("devkit: the page is off game's alone, on this PC, behind Developer views, with Safe use whole") {
  const json game = json::parse(space_pages()), off = json::parse(off_game_pages());
  CHECK(game.dump().find("devkit") == std::string::npos);
  json page;
  for (const json& p : off["pages"]) {
    if (p["id"] == "tools.devkit") page = p;
  }
  REQUIRE(page.is_object());
  CHECK(page["browser_only"] == true);
  CHECK(page["pc_only"] == true);
  CHECK(page["shown_with"] == "debug.panel");
  for (const std::string_view name : {kDevkitAgree, kDevkitCheck}) {
    CHECK(std::count(off["commands"].begin(), off["commands"].end(), json(name)) == 1);
    CHECK(std::count(off["sensitive_commands"].begin(), off["sensitive_commands"].end(), json(name)) == 1);
  }
  for (const json& t : off["topics"]) {
    if (t["id"] == json(kDevkitTopic)) CHECK(t["pc_only"] == true);
  }
  // Proposal 0002 §2.4, word for word.
  std::string text;
  for (const json& s : page["sections"]) {
    for (const json& b : s["blocks"]) {
      if (b["component"] == "statement") text += (text.empty() ? "" : " ") + b["props"]["text"].get<std::string>();
    }
  }
  CHECK(text ==
        "The EldenNet devkit reads your own copy of Elden Ring on your own PC, so that you can make and check mods and "
        "study your own install. It never changes the game's files, keeps no keys and shares nothing. Sharing the "
        "game's files, models, textures, text, sounds or keys; using the game's content commercially; leaking "
        "unreleased content; cheating, or any use online or against other players; getting round anti-cheat; using a "
        "copy of the game you do not own. The devkit is not built for any of these, and we will not help with them.");
}
