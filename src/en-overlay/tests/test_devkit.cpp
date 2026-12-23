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

TEST_CASE("devkit: Game texts names the tables, and says what stands under a number") {
  DevkitFacts f = devkit_fixture();
  f.texts = {};
  CHECK(devkit_texts_body(f, true)["sentence"] == "Reading the list of your game's texts.");
  f.texts.binders[0] = {true, DevkitFault::Damaged};
  f.texts.binders[1] = {true, DevkitFault::Damaged};
  CHECK(devkit_texts_body(f, true)["sentence"].get<std::string>().find("could not be read") != std::string::npos);

  f = devkit_fixture();
  json b = devkit_texts_body(f, true);
  CHECK(b["agreed"] == true);
  CHECK(b["sentence"] == "Number 1000 in table 10 of the item texts.");
  REQUIRE(b["rows"].size() == 3);
  CHECK(b["rows"][0] == json{{"id", "items/10"}, {"table", "10"}, {"kind", "Items"}, {"numbers", "40"}, {"texts", "30"}});
  CHECK(b["rows"][2]["id"] == "menus/10");
  CHECK(b["columns"].size() == 4);
  CHECK(item(b, "Text before") == "None");
  CHECK(item(b, "Text after") == "1010");
  REQUIRE(b["parts"].size() == 1);
  CHECK(b["parts"][0]["fields"].size() == 1);
  CHECK(b["parts"][0]["fields"][0]["value"] == "An invented text,\nin two lines.");
  CHECK(b["parts"][0]["fields"][0]["code"] == true);

  auto& s = *f.texts.shown;
  s.text.clear();
  b = devkit_texts_body(f, true);
  CHECK(b["sentence"] == "Number 1000 in table 10 of the item texts: its text is empty.");
  CHECK(b["parts"].empty());
  s.has = DevkitTexts::Shown::Has::NoText;
  CHECK(devkit_texts_body(f, true)["sentence"] == "Table 10 of the item texts has the number 1000, without a text.");
  s.has = DevkitTexts::Shown::Has::NoNumber;
  s.ask.binder = DevkitBinder::Menus;
  CHECK(devkit_texts_body(f, true)["sentence"] == "Table 10 of the menu texts and spoken lines has no number 1000.");
  s.ask.number.reset();
  b = devkit_texts_body(f, true);
  CHECK(b["sentence"] == "Table 10 of the menu texts and spoken lines holds no text.");
  CHECK(b["items"].empty());
  s.why = DevkitFault::Busy;
  CHECK(devkit_texts_body(f, true)["sentence"].get<std::string>().find("Another program") != std::string::npos);
  f.texts.shown.reset();
  f.texts.binders[1].why = DevkitFault::Damaged;  // one of the two files
  b = devkit_texts_body(f, true);
  CHECK(b["sentence"] == "Open a table below to see its first text.");
  CHECK(item(b, "Menu texts and spoken lines").get<std::string>().find("Steam") != std::string::npos);
  CHECK(item(b, "Item texts").is_null());
  f.texts.reading = true;
  CHECK(devkit_texts_body(f, true)["sentence"] == "Looking it up.");

  // Without the agreement, or with no reader, nothing of the game is in it.
  f = devkit_fixture();
  b = devkit_texts_body(f, false);
  CHECK(b["sentence"].get<std::string>().find("Nothing has been read") == 0);
  for (const char* member : {"rows", "items", "parts"}) CHECK(b[member].empty());
  f.state = State::Stopped;
  f.why = Why::Ended;
  b = devkit_texts_body(f, true);
  CHECK(b["sentence"] == "The devkit has stopped. Press Open my game again to start it again.");
  for (const char* member : {"rows", "items", "parts"}) CHECK(b[member].empty());
}

TEST_CASE("devkit: a very long text is cut between two letters, and the page says so") {
  DevkitFacts f = devkit_fixture();
  std::string& text = f.texts.shown->text;
  text.assign(kDevkitTextShown - 1, 'a');
  text += "\xE3\x81\x82 and more";  // a letter of three bytes across the limit
  json fields = devkit_texts_body(f, true)["parts"][0]["fields"];
  REQUIRE(fields.size() == 2);
  CHECK(fields[0]["value"] == std::string(kDevkitTextShown - 1, 'a'));
  CHECK_FALSE(fields.dump().empty());  // dump() throws on a letter cut in two
  text.assign(kDevkitTextShown, 'a');
  fields = devkit_texts_body(f, true)["parts"][0]["fields"];
  CHECK(fields.size() == 1);
  CHECK(fields[0]["value"].get<std::string>().size() == kDevkitTextShown);
}

TEST_CASE("devkit: Game texts' commands: a table from the list, a number, and the texts beside it") {
  Page p;
  CHECK(p.send(kDevkitTable, {{"id", "items/10"}})["error"] == "not_now");  // before the agreement
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  p.space.watched(sub(kDevkitTexts));
  CHECK(p.space.devkit_texts_open());
  CHECK_FALSE(p.space.devkit_open());
  CHECK(p.send(kDevkitTable, {{"id", "menus/10"}})["ok"] == true);
  CHECK(p.space.take_devkit_ask() == DevkitAsk{DevkitBinder::Menus, 10, std::nullopt});
  CHECK_FALSE(p.space.take_devkit_ask().has_value());
  CHECK(p.send(kDevkitText, {{"number", "250"}})["ok"] == true);
  CHECK(p.space.take_devkit_ask() == DevkitAsk{DevkitBinder::Items, 10, 250});
  CHECK(p.send(kDevkitText, {{"number", "-1"}})["ok"] == true);  // the game has numbers below 0
  CHECK(p.space.take_devkit_ask()->number == -1);
  CHECK(p.send(kDevkitAfter, json::object())["ok"] == true);
  CHECK(p.space.take_devkit_ask()->number == 1010);
  json a = p.send(kDevkitBefore, json::object());
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("no text before") != std::string::npos);
  for (const json& args : {json::object(), json{{"id", 10}}, json{{"id", "items/12"}}, json{{"id", "other/10"}}, json("x")}) {
    CHECK(p.send(kDevkitTable, args)["error"] == "invalid_value");
  }
  for (const json& number : {json(""), json("12a"), json(" 1"), json("+1"), json("2147483648"), json(12), json()}) {
    CHECK(p.send(kDevkitText, {{"number", number}})["error"] == "invalid_value");
  }
  CHECK_FALSE(p.space.take_devkit_ask().has_value());
  // The log names the command and how it went, never the table or the number.
  for (const auto& n : p.space.take_notes()) {
    if (n.topic == kDevkitAgree) continue;
    CHECK(n.key.empty());
  }
  p.devkit.texts.shown->why = DevkitFault::Busy;
  a = p.send(kDevkitAfter, json::object());
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("could not be read") != std::string::npos);
  p.devkit.texts.shown.reset();
  CHECK(p.send(kDevkitText, {{"number", "250"}})["error"] == "not_now");
  CHECK(p.send(kDevkitTable, {{"id", "items/10"}})["ok"] == true);
  CHECK(p.send(kDevkitAgree, {{"on", false}})["ok"] == true);
  CHECK_FALSE(p.space.take_devkit_ask().has_value());  // taken back with the agreement
  CHECK(p.send("devkit.other", json::object())["ok"] != true);
}

TEST_CASE("devkit: the pages are off game's alone, on this PC, behind Developer views, with Safe use whole") {
  const json game = json::parse(space_pages()), off = json::parse(off_game_pages());
  CHECK(game.dump().find("devkit") == std::string::npos);
  for (const std::string_view name :
       {kDevkitAgree, kDevkitCheck, kDevkitTable, kDevkitText, kDevkitBefore, kDevkitAfter}) {
    CHECK(std::count(off["commands"].begin(), off["commands"].end(), json(name)) == 1);
    CHECK(std::count(off["sensitive_commands"].begin(), off["sensitive_commands"].end(), json(name)) == 1);
  }
  int topics = 0;
  for (const json& t : off["topics"]) {
    if (t["id"] != json(kDevkitTopic) && t["id"] != json(kDevkitTexts)) continue;
    ++topics;
    CHECK(t["pc_only"] == true);
  }
  CHECK(topics == 2);
  // Proposal 0002 §2.4, word for word, with O78's line on the viewers.
  const std::string safe_use =
      "The EldenNet devkit reads your own copy of Elden Ring on your own PC, so that you can make and check mods and "
      "study your own install. It never changes the game's files, keeps no keys and shares nothing. The viewers are for "
      "looking at your own copy. Sharing the game's files, models, textures, text, sounds or keys; using the game's "
      "content commercially; leaking unreleased content; cheating, or any use online or against other players; getting "
      "round anti-cheat; using a copy of the game you do not own; using the viewers to pass the game's assets on, as "
      "images, captures or copies. The devkit is not built for any of these, and we will not help with them.";
  int pages = 0;
  for (const json& page : off["pages"]) {
    if (page["id"] != "tools.devkit" && page["id"] != "tools.texts") continue;
    ++pages;
    CHECK(page["browser_only"] == true);
    CHECK(page["pc_only"] == true);
    CHECK(page["shown_with"] == "debug.panel");
    std::string text;
    for (const json& s : page["sections"]) {
      for (const json& b : s["blocks"]) {
        if (b["component"] == "statement") text += (text.empty() ? "" : " ") + b["props"]["text"].get<std::string>();
      }
    }
    CHECK(text == safe_use);
  }
  CHECK(pages == 2);
}
