// Tools › Devkit (devkit.hpp; proposal 0013 §13): the page's words for each way the reader can stand, the agreement
// without which nothing starts, and that the game's own pages have none of it.
#include <doctest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "characters_fixture.hpp"
#include "devkit_fixture.hpp"
#include "en/overlay/space.hpp"

using namespace en::overlay;
using nlohmann::json;
using en::overlay::test::devkit_fixture;
using en::overlay::test::ferryman;
using en::overlay::test::lamplighter;
using en::overlay::test::weaver;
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
  CHECK(b["rows"].empty());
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
  f.own.lines = 0;
  json b = devkit_body(f, true);
  CHECK(b["sentence"] == "The devkit can read your copy of the game.");
  CHECK(b["checks"].size() == 3 + kDevkitParts);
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

TEST_CASE("devkit: EldenNet's own texts against the game's, with our file and line and never a word") {
  constexpr const char* kOwn = "EldenNet's own texts";
  DevkitFacts f = devkit_fixture();
  json b = devkit_body(f, true);
  CHECK(b["sentence"] == "The devkit can read your copy of the game.");  // whatever our texts are like
  CHECK(row(b, kOwn)["state"] == "warn");
  CHECK(row(b, kOwn)["detail"].get<std::string>().find("1 place has six words") == 0);
  CHECK(row(b, kOwn)["detail"].get<std::string>().ends_with(" See Same words."));  // every one of them is listed
  REQUIRE(b["rows"].size() == 2);
  CHECK(b["rows"][0] == json{{"id", "0"}, {"file", "personas/an_invented_one.toml"}, {"line", "40"}, {"word", "12"},
                             {"words", "7"}, {"texts", "2"}, {"kind", "Part of a text"}});
  CHECK(b["rows"][1]["kind"] == "A name");
  std::set<std::string> columns;
  for (const json& c : b["columns"]) columns.insert(c["id"].get<std::string>());
  for (const auto& [key, value] : b["rows"][0].items()) CHECK((key == "id" || columns.contains(key)));
  f.own.lines = 212;
  f.own.places[0].kind = DevkitOwnWords::Kind::Whole;
  b = devkit_body(f, true);
  CHECK(row(b, kOwn)["detail"].get<std::string>().find("212 places have six words") == 0);
  CHECK(row(b, kOwn)["detail"].get<std::string>().ends_with(" Same words lists the first 2 of 213."));
  CHECK(b["rows"][0]["kind"] == "A whole text");

  f.own.lines = 0;
  for (const auto& [names, words] : {std::pair{0U, "None of them has six words"}, std::pair{1U, "Nothing but 1 long name of"},
                                     std::pair{4U, "Nothing but 4 long names of"}}) {
    f.own.names = names;
    b = devkit_body(f, true);
    CHECK(row(b, kOwn)["state"] == "pass");
    CHECK(row(b, kOwn)["detail"].get<std::string>().find(words) == 0);
  }
  f.own = {};
  f.own.comparing = true;
  CHECK(row(devkit_body(f, true), kOwn)["state"] == "wait");
  f.own.known = true;
  f.own.why = DevkitFault::NoOodle;
  b = devkit_body(f, true);
  CHECK(row(b, kOwn)["state"] == "fail");
  CHECK(row(b, kOwn)["detail"].get<std::string>().find("unpacker") != std::string::npos);
  CHECK(b["rows"].empty());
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
  CHECK(p.send(kDevkitText, {{"id", "items/10"}})["error"] == "not_now");  // before the agreement
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  p.space.watched(sub(kDevkitTexts));
  CHECK(p.space.devkit_texts_open());
  CHECK_FALSE(p.space.devkit_open());
  CHECK(p.send(kDevkitText, {{"id", "menus/10"}})["ok"] == true);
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
    CHECK(p.send(kDevkitText, args)["error"] == "invalid_value");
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
  CHECK(p.send(kDevkitText, {{"id", "items/10"}})["ok"] == true);
  CHECK(p.send(kDevkitAgree, {{"on", false}})["ok"] == true);
  CHECK_FALSE(p.space.take_devkit_ask().has_value());  // taken back with the agreement
  CHECK(p.send("devkit.other", json::object())["ok"] != true);
}

TEST_CASE("devkit: the pages are off game's alone, on this PC, behind Developer views, with Safe use whole") {
  const json game = json::parse(space_pages()), off = json::parse(off_game_pages());
  CHECK(game.dump().find("devkit") == std::string::npos);
  for (const std::string_view name :
       {kDevkitAgree, kDevkitCheck, kDevkitText, kDevkitBefore, kDevkitAfter, kDevkitPicture,
        kDevkitPictureBefore, kDevkitPictureAfter, kDevkitModel, kDevkitModelBefore, kDevkitModelAfter}) {
    CHECK(std::count(off["commands"].begin(), off["commands"].end(), json(name)) == 1);
    CHECK(std::count(off["sensitive_commands"].begin(), off["sensitive_commands"].end(), json(name)) == 1);
  }
  int topics = 0;
  for (const json& t : off["topics"]) {
    if (t["id"].get<std::string>().rfind("devkit", 0) != 0) continue;
    ++topics;
    CHECK(t["pc_only"] == true);
  }
  CHECK(topics == 10);
  // The maps, as the reader's tiles have them: their levels' places, and the finest first.
  CHECK_FALSE(game.contains("maps"));
  REQUIRE(off["maps"].size() == kDevkitSheets.size());
  for (std::size_t i = 0; i < kDevkitSheets.size(); ++i) {
    const json& m = off["maps"][i];
    CHECK(m["id"] == json(kDevkitSheets[i]));
    CHECK(m["revision"] == json(kDevkitSheets[i]));
    if (i >= kDevkitMaps) {  // the square a picture or a model lies on: each level half the one before, down to one tile
      REQUIRE(m["levels"].size() == kDevkitPicturePlaces.size());
      for (std::size_t level = 0; level < kDevkitPicturePlaces.size(); ++level) {
        const std::uint32_t n = kDevkitPicturePlaces[level];
        CHECK(n == 16u >> level);
        CHECK(m["levels"][level] == json{{"tiles", {n, n}}, {"scale", 1.0 / (1 << level)}});
      }
      continue;
    }
    REQUIRE(m["levels"].size() == kDevkitPlaces.size());
    for (std::size_t level = 0; level < kDevkitPlaces.size(); ++level) {
      CHECK(m["levels"][level]["tiles"] == json::array({kDevkitPlaces[level], kDevkitPlaces[level]}));
    }
    CHECK_FALSE(m.contains("name"));  // the game's own names for its maps are not ours to ship
  }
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
    if (page["id"] != "tools.devkit" && page["id"] != "tools.texts" && page["id"] != "tools.map" &&
        page["id"] != "tools.pictures" && page["id"] != "tools.models") {
      continue;
    }
    ++pages;
    CHECK(page["browser_only"] == true);
    CHECK(page["pc_only"] == true);
    CHECK(page["shown_with"] == "debug.panel");
    std::vector<json> lists;  // of sections: the page's own, or each tab's
    if (page.contains("sections")) lists.push_back(page["sections"]);
    if (page.contains("tabs")) {
      for (const json& tab : page["tabs"]) lists.push_back(tab["sections"]);
    }
    CHECK(lists.size() == (page["id"] == "tools.map" ? 3 : 1));
    for (const json& sections : lists) {
      std::string text;
      for (const json& s : sections) {
        for (const json& b : s["blocks"]) {
          if (b.value("component", "") != "statement") continue;
          text += (text.empty() ? "" : " ") + b["props"]["text"].get<std::string>();
        }
      }
      CHECK(text == safe_use);
    }
  }
  CHECK(pages == 5);
}

TEST_CASE("devkit: Game map in words") {
  DevkitFacts f = devkit_fixture();
  json b = devkit_map_body(f, true);
  CHECK(b["sentence"] == "The map as your copy of the game has it, with every map fragment found.");
  CHECK(item(b, "Above ground") == "700 pictures at the finest size.");
  CHECK(item(b, "The expansion") == "1 picture at the finest size.");
  f.map.places[2] = 0;
  CHECK(item(devkit_map_body(f, true), "The expansion") == "Not in your copy of the game.");
  f.map.failed = 1;
  f.map.last = DevkitFault::Damaged;
  CHECK(devkit_map_body(f, true)["sentence"].get<std::string>().find("A piece of the map could not be read. ") == 0);
  f.map.failed = 12;
  CHECK(devkit_map_body(f, true)["sentence"].get<std::string>().find("12 pieces of the map could not be read. ") == 0);
  f.map.places = {};
  CHECK(devkit_map_body(f, true)["sentence"] == "The devkit found no map picture in your copy of the game.");
  f.map.why = DevkitFault::Busy;
  b = devkit_map_body(f, true);
  CHECK(b["sentence"].get<std::string>().find("Another program") != std::string::npos);
  CHECK(b["items"].empty());
  f.map = {};
  CHECK(devkit_map_body(f, true)["sentence"] == "Reading the list of your game's map pictures.");
  f = devkit_fixture();
  b = devkit_map_body(f, false);
  CHECK(b["sentence"].get<std::string>().find("Nothing has been read") == 0);
  CHECK(b["items"].empty());
}

TEST_CASE("devkit: which tile a view asks for") {
  const json good{{"v", 1}, {"t", "tile"}, {"space", "eldennet"}, {"map", kDevkitSheets[1]}, {"kind", "image"},
                  {"rev", 1}, {"level", 1}, {"x", 30}, {"y", 2}};
  const auto read = [](const json& f) { return devkit_tile(json::parse(f.dump())); };  // as it comes: from its text
  const auto with = [&](const char* key, json value) {
    json f = good;
    f[key] = std::move(value);
    return read(f);
  };
  CHECK(read(good) == DevkitTile{DevkitSheet::Under, 1, 30, 2});
  CHECK(with("y", 30) == DevkitTile{DevkitSheet::Under, 1, 30, 30});
  CHECK_FALSE(with("map", "devkit.map").has_value());
  CHECK_FALSE(with("map", "devkit.picture").has_value());  // whose places at this level end at 8
  json picture = good;
  picture["map"] = "devkit.picture";
  for (std::uint32_t level = 0; level < kDevkitPicturePlaces.size(); ++level) {
    picture["level"] = level;
    picture["x"] = picture["y"] = kDevkitPicturePlaces[level] - 1;
    const auto last = static_cast<std::uint8_t>(kDevkitPicturePlaces[level] - 1);
    CHECK(read(picture) == DevkitTile{DevkitSheet::Picture, static_cast<std::uint8_t>(level), last, last});
    picture["y"] = kDevkitPicturePlaces[level];
    CHECK_FALSE(read(picture).has_value());
  }
  picture["level"] = kDevkitPicturePlaces.size();
  picture["y"] = 0;
  CHECK_FALSE(read(picture).has_value());
  picture = good;
  picture["map"] = "devkit.model";
  picture["level"] = 2;
  picture["x"] = picture["y"] = 3;
  CHECK(read(picture) == DevkitTile{DevkitSheet::Model, 2, 3, 3});
  picture["x"] = 4;
  CHECK_FALSE(read(picture).has_value());
  CHECK_FALSE(with("kind", "height").has_value());
  CHECK_FALSE(with("level", 3).has_value());
  CHECK_FALSE(with("x", 31).has_value());
  CHECK_FALSE(with("x", -1).has_value());
  CHECK_FALSE(with("y", 31).has_value());
  CHECK_FALSE(with("y", "2").has_value());
  CHECK_FALSE(with("level", 2).has_value());  // whose places end at 9
  json none = good;
  none.erase("x");
  CHECK_FALSE(read(none).has_value());
  CHECK_FALSE(read(json("tile")).has_value());
}

TEST_CASE("devkit: a map's revision goes up when its tiles come and when they go, also once nobody watches it") {
  using Given = Space::TileGiven;
  Page p;
  const auto revisions = [&](std::uint64_t now) {
    json out = json::object();
    for (const std::string& f : p.frames(now)) {
      const json frame = json::parse(f);
      if (frame["topic"] != json(kDevkitMap)) out[frame["topic"].get<std::string>()] = frame["body"]["rev"];
    }
    return out;
  };
  const auto asked = [&](std::uint64_t rev, std::uint64_t reply, std::size_t sheet = 0) {
    return p.space.tile(json{{"v", 1}, {"t", "tile"}, {"space", "eldennet"}, {"map", kDevkitSheets[sheet]},
                             {"kind", "image"}, {"rev", rev}, {"level", 0}, {"x", 3}, {"y", 4}}.dump(),
                        p.facts, reply);
  };
  const std::string base(kDevkitSheets[0]), under(kDevkitSheets[1]), expansion(kDevkitSheets[2]);
  p.devkit.map.places[2] = 0;
  p.space.watched(sub(kDevkitMap));
  p.space.watched(sub(base));
  CHECK(p.space.devkit_map_open());
  CHECK(revisions(1'000).empty());  // not agreed to: nothing is shown, and nothing said
  CHECK(asked(0, 1) == Given::None);
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  CHECK(revisions(1'100) == json{{base, 1}});
  CHECK(revisions(1'200).empty());
  p.space.watched(sub(under));  // the other tabs are opened; the map that isn't there has no revision
  p.space.watched(sub(expansion));
  CHECK(revisions(1'300) == json{{under, 1}});
  p.space.watched(sub(base));  // another view
  CHECK(revisions(1'350) == json{{base, 1}});

  CHECK(asked(1, 11) == Given::Later);
  CHECK(asked(1, 12, 1) == Given::Later);
  CHECK(asked(1, 13, 2) == Given::Stale);
  CHECK(asked(2, 14) == Given::Stale);
  CHECK(p.space.tile("nonsense", p.facts, 15) == Given::None);
  const auto tiles = p.space.take_devkit_tiles();
  REQUIRE(tiles.size() == 2);
  CHECK(tiles[0] == DevkitTileAsked{11, {DevkitSheet::Base, 0, 3, 4}});
  CHECK(tiles[1] == DevkitTileAsked{12, {DevkitSheet::Under, 0, 3, 4}});
  CHECK(p.space.take_devkit_tiles().empty());

  p.devkit.opened = 2;  // opened anew between two looks: the tiles are another opening's
  CHECK(asked(1, 16) == Given::Stale);
  CHECK(revisions(1'400) == json{{base, 2}, {under, 2}});
  p.space.unwatched(sub(base, "unsub"));
  p.space.unwatched(sub(under, "unsub"));
  p.space.unwatched(sub(expansion, "unsub"));
  p.devkit = {};  // the reader has ended, as nobody watches: GraceUI's tiles are to go too
  CHECK(revisions(1'500) == json{{base, 3}, {under, 3}});
  CHECK(asked(3, 17) == Given::None);
  CHECK(revisions(1'600).empty());
  p.devkit = devkit_fixture();
  p.devkit.opened = 3;
  CHECK(revisions(1'700) == json{{base, 4}, {under, 4}});
  p.space.set_value("debug.panel", false);  // Developer views off
  CHECK(asked(4, 18) == Given::Stale);
  CHECK(revisions(1'800) == json{{base, 5}, {under, 5}});  // the expansion's was never told of
  CHECK(p.space.take_devkit_tiles().empty());
}

TEST_CASE("devkit: Game pictures in words") {
  DevkitFacts f = devkit_fixture();
  auto& p = f.pictures;
  json b = devkit_pictures_body(f, true);
  CHECK(b["agreed"] == true);
  CHECK(b["sentence"] == "Number 100.");
  CHECK(item(b, "Size") == "1024 by 1024 pixels");
  CHECK(item(b, "Format") == "BC7");
  CHECK(item(b, "Mip levels in the file") == "1");
  CHECK(item(b, "Quality") == "High");
  CHECK(item(b, "Number before") == "99");
  CHECK(item(b, "Number after") == "None");
  CHECK(item(b, "Not in the list").is_null());
  CHECK(b["columns"].size() == 4);
  REQUIRE(b["rows"].size() == 1);
  CHECK(b["rows"][0] == json{{"id", "0"}, {"picture", "1"}, {"name", "an_invented_icon"},
                             {"size", "1024 by 1024 pixels"}, {"format", "BC7"}});

  auto& s = *p.shown;
  s.low = true;
  s.images.push_back({"another", "BC4", 40, 20, 1, 1, false});
  s.more = 3;
  b = devkit_pictures_body(f, true);
  CHECK(b["sentence"] == "Number 100, picture 1 of 5.");
  CHECK(item(b, "Quality") == "Low: your game has no high one.");
  CHECK(item(b, "Not in the list") == "3 more pictures");
  p.failed = 1;
  p.last = DevkitFault::Damaged;
  CHECK(devkit_pictures_body(f, true)["sentence"].get<std::string>().find("Number 100: a piece of the picture") == 0);
  p.failed = 4;
  CHECK(devkit_pictures_body(f, true)["sentence"].get<std::string>().find("Number 100: 4 pieces of the picture") == 0);
  s.ask.image = 1;  // of a form the reader can't unpack: its size is told, and nothing drawn
  b = devkit_pictures_body(f, true);
  CHECK(b["sentence"] == "Number 100: this picture is of a form that the viewer can't show.");
  CHECK(item(b, "Size") == "40 by 20 pixels");
  CHECK(devkit_picture(p) == nullptr);
  CHECK(devkit_shows(f, DevkitSheet::Picture) == 0);
  s.images.clear();
  s.more = 0;
  CHECK(devkit_pictures_body(f, true)["sentence"] == "Your game has number 100, with no picture in it.");
  s.has = false;
  b = devkit_pictures_body(f, true);
  CHECK(b["sentence"] == "Your game has no picture under number 100.");
  CHECK(item(b, "Number before") == "99");  // the way on
  CHECK(b["rows"].empty());
  s.why = DevkitFault::TooLarge;
  b = devkit_pictures_body(f, true);
  CHECK(b["sentence"] == "The pictures under number 100 are too large for the viewer.");
  CHECK(item(b, "Number before") == "99");  // and on from one that can't be read
  s.before.reset();
  CHECK(devkit_pictures_body(f, true)["items"].empty());  // the list itself could not be
  s.why = DevkitFault::Damaged;
  CHECK(devkit_pictures_body(f, true)["sentence"].get<std::string>().find("Steam") != std::string::npos);

  p.shown.reset();
  CHECK(devkit_pictures_body(f, true)["sentence"] ==
        "Your game has 1200 item icons. Type a number, or press Next to see the first.");
  p.reading = true;
  CHECK(devkit_pictures_body(f, true)["sentence"] == "Looking it up.");
  p.count = 0;
  CHECK(devkit_pictures_body(f, true)["sentence"] == "The devkit found no item icon in your copy of the game.");
  p.why = DevkitFault::Busy;
  CHECK(devkit_pictures_body(f, true)["sentence"].get<std::string>().find("Another program") != std::string::npos);
  p = {};
  CHECK(devkit_pictures_body(f, true)["sentence"] == "Reading the list of your game's pictures.");

  // Without the agreement, or with no reader, nothing of the game is in it.
  f = devkit_fixture();
  b = devkit_pictures_body(f, false);
  CHECK(b["sentence"].get<std::string>().find("Nothing has been read") == 0);
  for (const char* member : {"rows", "items"}) CHECK(b[member].empty());
  f.state = State::Stopped;
  f.why = Why::Ended;
  b = devkit_pictures_body(f, true);
  CHECK(b["sentence"] == "The devkit has stopped. Press Open my game again to start it again.");
  for (const char* member : {"rows", "items"}) CHECK(b[member].empty());
  CHECK(devkit_shows(f, DevkitSheet::Picture) == 0);
}

TEST_CASE("devkit: Game pictures' commands: a number, those beside it, and another picture of the same number") {
  Page p;
  CHECK(p.send(kDevkitPicture, {{"number", "7"}})["error"] == "not_now");  // before the agreement
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  p.space.watched(sub(kDevkitPictures));
  CHECK(p.space.devkit_pictures_open());
  CHECK_FALSE(p.space.devkit_map_open());
  CHECK_FALSE(p.space.devkit_texts_open());
  CHECK(p.send(kDevkitPicture, {{"number", "7"}})["ok"] == true);
  CHECK(p.space.take_devkit_picture() == DevkitPictureAsk{7, 0});
  CHECK_FALSE(p.space.take_devkit_picture().has_value());
  CHECK(p.send(kDevkitPictureBefore, json::object())["ok"] == true);
  CHECK(p.space.take_devkit_picture() == DevkitPictureAsk{99, 0});
  json a = p.send(kDevkitPictureAfter, json::object());
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("no picture after") != std::string::npos);
  p.devkit.pictures.shown->images.push_back({"another", "BC7", 256, 256, 1, 1, true});
  CHECK(p.send(kDevkitPicture, {{"id", "1"}})["ok"] == true);
  CHECK(p.space.take_devkit_picture() == DevkitPictureAsk{100, 1});
  for (const json& id : {json("2"), json("-1"), json(""), json("x"), json(1), json()}) {
    CHECK(p.send(kDevkitPicture, {{"id", id}})["error"] == "invalid_value");
  }
  for (const json& number : {json(""), json("12a"), json(" 1"), json("-1"), json("2147483648"), json(12), json()}) {
    CHECK(p.send(kDevkitPicture, {{"number", number}})["error"] == "invalid_value");
  }
  // The log names the command and how it went, never the number.
  for (const auto& n : p.space.take_notes()) {
    if (n.topic == kDevkitAgree) continue;
    CHECK(n.key.empty());
  }
  p.devkit.pictures.shown->why = DevkitFault::Busy;
  CHECK(p.send(kDevkitPictureBefore, json::object())["ok"] == true);  // the one beside it may well read
  CHECK(p.space.take_devkit_picture() == DevkitPictureAsk{99, 0});
  p.devkit.pictures.shown->before.reset();
  a = p.send(kDevkitPictureBefore, json::object());
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("could not be read") != std::string::npos);

  // With none shown yet, Next shows the first and Previous has nothing to go by.
  p.devkit.pictures.shown.reset();
  CHECK(p.send(kDevkitPictureBefore, json::object())["error"] == "not_now");
  CHECK(p.send(kDevkitPicture, {{"id", "0"}})["error"] == "invalid_value");
  CHECK(p.send(kDevkitPictureAfter, json::object())["ok"] == true);
  CHECK(p.send(kDevkitAgree, {{"on", false}})["ok"] == true);
  CHECK_FALSE(p.space.take_devkit_picture().has_value());  // taken back with the agreement
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  CHECK(p.send(kDevkitPictureAfter, json::object())["ok"] == true);
  CHECK(p.space.take_devkit_picture() == DevkitPictureAsk{1, 0});
  p.devkit.pictures.first.reset();
  CHECK(p.send(kDevkitPictureAfter, json::object())["error"] == "not_now");
}

TEST_CASE("devkit: each picture shown is a revision of its own, and goes with the agreement") {
  using Given = Space::TileGiven;
  Page p;
  const auto revision = [&](std::uint64_t now) {
    std::uint32_t out = 0;
    for (const std::string& f : p.frames(now)) {
      const json frame = json::parse(f);
      if (frame["topic"] == json(kDevkitSheets[3])) out = frame["body"]["rev"].get<std::uint32_t>();
    }
    return out;
  };
  const auto asked = [&](std::uint64_t rev, std::uint64_t reply) {
    return p.space.tile(json{{"v", 1}, {"t", "tile"}, {"space", "eldennet"}, {"map", kDevkitSheets[3]},
                             {"kind", "image"}, {"rev", rev}, {"level", 4}, {"x", 0}, {"y", 0}}.dump(),
                        p.facts, reply);
  };
  p.space.watched(sub(kDevkitPictures));
  p.space.watched(sub(kDevkitSheets[3]));
  CHECK(revision(1'000) == 0);
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  CHECK(revision(1'100) == 1);
  CHECK(asked(1, 5) == Given::Later);
  const auto tiles = p.space.take_devkit_tiles();
  REQUIRE(tiles.size() == 1);
  CHECK(tiles[0] == DevkitTileAsked{5, {DevkitSheet::Picture, 4, 0, 0}});
  p.devkit.pictures.turn = 2;  // another picture
  CHECK(asked(1, 6) == Given::Stale);
  CHECK(revision(1'200) == 2);
  p.devkit.pictures.shown->has = false;  // and a number the game hasn't: the last picture goes
  CHECK(revision(1'300) == 3);
  CHECK(asked(3, 7) == Given::None);
  p.devkit.pictures.shown->has = true;
  p.devkit.pictures.turn = 3;
  CHECK(revision(1'400) == 4);
  REQUIRE(p.send(kDevkitAgree, {{"on", false}})["ok"] == true);
  CHECK(revision(1'500) == 5);
  CHECK(p.space.take_devkit_tiles().empty());
}

TEST_CASE("devkit: Game models in words") {
  DevkitFacts f = devkit_fixture();
  auto& m = f.models;
  const auto sentence = [&] { return devkit_models_body(f, true)["sentence"].get<std::string>(); };
  json b = devkit_models_body(f, true);
  CHECK(b["agreed"] == true);
  CHECK(b["sentence"] == "Number 50, the whole model.");
  CHECK(item(b, "Size of the whole") == "1.20 m across, 2.05 m high, 0.80 m from front to back");
  CHECK(item(b, "Triangles") == "1500");
  CHECK(item(b, "Pieces") == "2");
  CHECK(item(b, "Turned") == "45 degrees to the right");
  CHECK(item(b, "Seen from") == "15 degrees above");
  CHECK(item(b, "Number before") == "40");
  CHECK(item(b, "Number after") == "60");
  CHECK(item(b, "Not in the list").is_null());
  REQUIRE(b["ways"]["rows"].size() == 6);
  CHECK(b["ways"]["rows"][0] == json{{"id", "turn/left"}, {"way", "To the left"}, {"by", "15 degrees"}});
  REQUIRE(b["pieces"]["rows"].size() == 3);
  CHECK(b["pieces"]["rows"][0] == json{{"id", "piece/all"}, {"piece", "The whole model"}, {"triangles", "1500"}, {"drawn", "Partly as grey clay"}});
  CHECK(b["pieces"]["rows"][2] == json{{"id", "piece/1"}, {"piece", "2"}, {"triangles", "300"}, {"drawn", "As grey clay"}});
  CHECK(b["pieces"]["rows"][1]["drawn"] == "In its colours");
  for (const char* table : {"ways", "pieces"}) {  // each column is one of a row's members
    for (const json& c : b[table]["columns"]) CHECK(b[table]["rows"][0].contains(c["id"].get<std::string>()));
  }

  // Every side and height in words.
  const std::vector<std::pair<std::uint32_t, std::string>> turns = {
      {0, "As the file has it"}, {1, "15 degrees to the right"}, {11, "165 degrees to the right"},
      {12, "Half round"}, {13, "165 degrees to the left"}, {23, "15 degrees to the left"}};
  for (const auto& [turn, words] : turns) {
    m.shown->ask.turn = turn;
    CHECK(item(devkit_models_body(f, true), "Turned") == words);
  }
  const std::vector<std::pair<std::int32_t, std::string>> tilts = {
      {0, "The height of its middle"}, {5, "75 degrees above"}, {6, "Straight above"}, {-1, "15 degrees below"},
      {-6, "Straight below"}};
  for (const auto& [tilt, words] : tilts) {
    m.shown->ask.tilt = tilt;
    CHECK(item(devkit_models_body(f, true), "Seen from") == words);
  }

  auto& s = *m.shown;
  s.pieces[1].coloured = true;
  CHECK(devkit_models_body(f, true)["pieces"]["rows"][0]["drawn"] == "In its colours");
  s.pieces[0].coloured = s.pieces[1].coloured = false;
  CHECK(devkit_models_body(f, true)["pieces"]["rows"][0]["drawn"] == "As grey clay");
  s.more = 3;
  s.ask.piece = 1;
  b = devkit_models_body(f, true);
  CHECK(b["sentence"] == "Number 50, piece 2 of 5.");
  CHECK(item(b, "Not in the list") == "3 more pieces");
  s.pieces[1].triangles = 0;
  CHECK(sentence() == "Number 50, piece 2 of 5: there is no shape in it.");
  CHECK(devkit_model(m) == nullptr);
  b = devkit_models_body(f, true);
  CHECK(b["ways"]["rows"].empty());  // nothing to turn
  CHECK(item(b, "Turned").is_null());
  CHECK(b["pieces"]["rows"].size() == 3);  // the way back to the whole
  s.pieces[1].why = DevkitFault::Malformed;
  CHECK(sentence().find("Number 50, piece 2 of 5: it could not be read. ") == 0);
  CHECK(devkit_models_body(f, true)["pieces"]["rows"][2]["triangles"] == "Could not be read");
  CHECK(devkit_models_body(f, true)["pieces"]["rows"][2]["drawn"] == "Not drawn");
  s.ask.piece = 7;  // that isn't there
  CHECK(devkit_model(m) == nullptr);
  CHECK(sentence().find("there is no shape in it") != std::string::npos);
  s.ask.piece.reset();
  CHECK(sentence() == "Number 50, the whole model, without a piece that could not be read.");
  s.pieces.push_back({DevkitFault::Damaged, 0, 0});
  CHECK(sentence() == "Number 50, the whole model, without 2 pieces that could not be read.");
  m.failed = 1;
  m.last = DevkitFault::TooLarge;
  CHECK(sentence().find("Number 50, the whole model: a part of the picture could not be drawn. ") == 0);
  m.failed = 4;
  CHECK(sentence().find("Number 50, the whole model: 4 parts of the picture") == 0);
  s.triangles = 0;
  CHECK(sentence().find("Number 50, the whole model: it could not be read. ") == 0);
  CHECK(devkit_shows(f, DevkitSheet::Model) == 0);
  s.pieces.clear();
  s.more = 0;
  CHECK(sentence() == "Number 50, the whole model: there is no shape in it.");
  CHECK(devkit_models_body(f, true)["pieces"]["rows"].empty());
  s.has = false;
  b = devkit_models_body(f, true);
  CHECK(b["sentence"] == "Your game has no character's model under number 50.");
  CHECK(item(b, "Number before") == "40");  // the way on
  CHECK(item(b, "Triangles").is_null());
  s.why = DevkitFault::TooLarge;
  CHECK(sentence() == "The model under number 50 is too large for the viewer.");
  CHECK(item(devkit_models_body(f, true), "Number after") == "60");  // and on from one that can't be read
  s.why = DevkitFault::Damaged;
  CHECK(sentence().find("Steam") != std::string::npos);
  s.before.reset();
  s.after.reset();
  CHECK(devkit_models_body(f, true)["items"].empty());

  m.reading = DevkitModelAsk{77, std::nullopt, 0, 0};
  CHECK(sentence() == "Looking up number 77.");
  m.reading.reset();
  m.shown.reset();
  CHECK(sentence() == "Your game has 12 characters with a model. Choose somebody under By name, type a number, or press Next to "
                      "see the first.");
  m.count = 0;
  CHECK(sentence() == "The devkit found no character's model in your copy of the game.");
  m.why = DevkitFault::Busy;
  CHECK(sentence().find("Another program") != std::string::npos);
  m = {};
  CHECK(sentence() == "Reading the list of your game's models.");

  // Without the agreement, or with no reader, nothing of the game is in it.
  const auto bare = [](const json& body) {
    return body["items"].empty() && body["ways"]["rows"].empty() && body["pieces"]["rows"].empty();
  };
  f = devkit_fixture();
  b = devkit_models_body(f, false);
  CHECK(b["sentence"].get<std::string>().find("Nothing has been read") == 0);
  CHECK(bare(b));
  f.state = State::Stopped;
  f.why = Why::Ended;
  b = devkit_models_body(f, true);
  CHECK(b["sentence"] == "The devkit has stopped. Press Open my game again to start it again.");
  CHECK(bare(b));
  CHECK(devkit_shows(f, DevkitSheet::Model) == 0);
}

TEST_CASE("devkit: whose model it is, by the number of a character's row") {
  CHECK(devkit_model_of(20100000) == 2010);
  CHECK(devkit_model_of(46049999) == 4604);
  CHECK(devkit_model_of(1000000) == 100);
  CHECK(devkit_model_of(99999999) == 9999);
  // The shared human body's rows, and the ones that nobody sees, tell nobody apart.
  for (const std::uint32_t row : {0u, 9999u, 10000000u, 10003000u, 100000000u, 523130000u, 4294967295u}) {
    CHECK_FALSE(devkit_model_of(row).has_value());
  }
}

TEST_CASE("devkit: whose name may stand beside a model") {
  using Bodies = std::vector<DevkitBody>;
  const auto of = [](const Bodies& b) { return devkit_models_of(b); };
  CHECK(of({{62910100, true}, {34510179, true}, {34510100, true}}) == std::vector<std::int32_t>{3451, 6291});
  const std::vector<std::int32_t> one{2010};
  CHECK(of({{20101000, true}, {20109120, false}}) == one);  // the same model at a later stage
  CHECK(of({{20101000, true}, {39509038, false}}) == one);  // one that a stage brings: not told
  // Somebody who has the human body too is on no list, whichever of the two the file names first, and sure or not.
  CHECK(of({{523130000, true}, {39509000, true}}).empty());
  CHECK(of({{37301000, true}, {523160010, false}}).empty());
  CHECK(of({{10000000, true}}).empty());
  CHECK(of({}).empty());
}

TEST_CASE("devkit: Game models by name: EldenNet's people with a model of their own") {
  Page p;
  CharacterFacts people;
  people.rows = {ferryman(), lamplighter(), weaver()};
  REQUIRE(people.rows[1].models.empty());
  p.facts.characters = &people;
  CHECK(p.space.body(kDevkitModels, p.facts)["people"]["rows"].empty());  // before the agreement
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  json b = p.space.body(kDevkitModels, p.facts);
  REQUIRE(b["people"]["rows"].size() == 3);  // one of them has two
  CHECK(b["people"]["rows"][0] == json{{"id", "person/50/persona.ferryman"}, {"name", "Old Bram"}, {"number", "50"}});
  CHECK(b["people"]["rows"][1] == json{{"id", "person/61/persona.weaver"}, {"name", "Ysolde"}, {"number", "61"}});
  for (const json& c : b["people"]["columns"]) CHECK(b["people"]["rows"][0].contains(c["id"].get<std::string>()));
  CHECK(item(b, "Whose it is") == "Old Bram");  // the model shown is 50
  p.devkit.models.shown->ask.number = 61;
  CHECK(item(p.space.body(kDevkitModels, p.facts), "Whose it is") == "Ysolde");
  p.devkit.models.shown->ask.number = 63;
  CHECK(item(p.space.body(kDevkitModels, p.facts), "Whose it is").is_null());
  // One that two of them share is beside neither, for one person may go by two names.
  people.rows[1].models = {61};
  p.devkit.models.shown->ask.number = 61;
  b = p.space.body(kDevkitModels, p.facts);
  CHECK(b["people"]["rows"].size() == 2);
  CHECK(b.dump().find("person/61") == std::string::npos);
  CHECK(item(b, "Whose it is").is_null());
  people.rows[1].models.clear();

  // Show asks for the number, whole, and seen from where the last one was.
  p.devkit.models.shown->ask.piece = 1;
  CHECK(p.send(kDevkitModel, {{"id", "person/61/persona.weaver"}})["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{61, std::nullopt, 3, 1});
  for (const char* id : {"person/", "person//persona.weaver", "person/-1/persona.weaver", "person/a/b", "person/99999999999/x"}) {
    CHECK(p.send(kDevkitModel, {{"id", id}})["error"] == "invalid_value");
  }
  CHECK_FALSE(p.space.take_devkit_model().has_value());

  // With no reader's answer yet the names are there all the same; with no game open, or no content, none is.
  p.devkit.models = {};
  CHECK(p.space.body(kDevkitModels, p.facts)["people"]["rows"].size() == 3);
  p.devkit.state = State::Stopped;
  CHECK(p.space.body(kDevkitModels, p.facts)["people"]["rows"].empty());
  p.devkit.state = State::Open;
  p.facts.characters = nullptr;
  CHECK(p.space.body(kDevkitModels, p.facts)["people"]["rows"].empty());
}

TEST_CASE("devkit: Game models' commands: a number, those beside it, a piece, and each way to turn it") {
  Page p;
  const auto way = [&](const char* id) { return p.send(kDevkitModel, {{"id", id}}); };
  CHECK(p.send(kDevkitModel, {{"number", "7"}})["error"] == "not_now");  // before the agreement
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  p.space.watched(sub(kDevkitModels));
  CHECK(p.space.devkit_models_open());
  CHECK_FALSE(p.space.devkit_pictures_open());
  // Another number, whole, and seen from where the last one was.
  CHECK(p.send(kDevkitModel, {{"number", "7"}})["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{7, std::nullopt, 3, 1});
  CHECK_FALSE(p.space.take_devkit_model().has_value());
  p.devkit.models.shown->ask.piece = 1;
  CHECK(p.send(kDevkitModelBefore, json::object())["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{40, std::nullopt, 3, 1});
  CHECK(p.send(kDevkitModelAfter, json::object())["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{60, std::nullopt, 3, 1});

  // A piece, and the whole again.
  CHECK(way("piece/0")["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{50, 0, 3, 1});
  CHECK(way("piece/all")["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{50, std::nullopt, 3, 1});
  for (const json& id : {json("piece/2"), json("piece/-1"), json("piece/"), json("0"), json("turn/up"), json(""), json(1), json()}) {
    CHECK(p.send(kDevkitModel, {{"id", id}})["error"] == "invalid_value");
  }

  // Each way of turning, the piece kept; two presses before the reader is told are two steps.
  const std::vector<std::pair<const char*, DevkitModelAsk>> ways = {
      {"turn/left", {50, 1, 2, 1}}, {"turn/right", {50, 1, 4, 1}}, {"turn/half", {50, 1, 15, 1}},
      {"turn/higher", {50, 1, 3, 2}}, {"turn/lower", {50, 1, 3, 0}}, {"turn/first", {50, 1, 0, 0}}};
  for (const auto& [id, want] : ways) {
    CHECK(way(id)["ok"] == true);
    CHECK(p.space.take_devkit_model() == want);
  }
  CHECK(way("turn/left")["ok"] == true);
  CHECK(way("turn/left")["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{50, 1, 1, 1});
  p.devkit.models.shown->ask.turn = 0;
  CHECK(way("turn/left")["ok"] == true);
  CHECK(p.space.take_devkit_model()->turn == 23);
  p.devkit.models.shown->ask.turn = 23;
  CHECK(way("turn/right")["ok"] == true);
  CHECK(p.space.take_devkit_model()->turn == 0);
  p.devkit.models.shown->ask.tilt = 6;
  json a = way("turn/higher");
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("straight above") != std::string::npos);
  p.devkit.models.shown->ask.tilt = -6;
  a = way("turn/lower");
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("straight below") != std::string::npos);

  // While another number is being read, a turn is of that one, and no piece of the last one is taken for its own.
  p.devkit.models.reading = DevkitModelAsk{60, std::nullopt, 5, 0};
  CHECK(way("turn/right")["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{60, std::nullopt, 6, 0});
  CHECK(way("piece/0")["error"] == "invalid_value");
  p.devkit.models.reading.reset();

  for (const json& number : {json(""), json("12a"), json(" 1"), json("-1"), json("2147483648"), json(12), json()}) {
    CHECK(p.send(kDevkitModel, {{"number", number}})["error"] == "invalid_value");
  }
  // The log names the command and how it went, never the number.
  for (const auto& n : p.space.take_notes()) {
    if (n.topic == kDevkitAgree) continue;
    CHECK(n.key.empty());
  }
  p.devkit.models.shown->why = DevkitFault::Busy;
  CHECK(way("turn/left")["error"] == "not_now");  // nothing to turn
  CHECK(p.send(kDevkitModelBefore, json::object())["ok"] == true);  // the one beside it may well read
  CHECK(p.space.take_devkit_model()->number == 40);
  p.devkit.models.shown->before.reset();
  a = p.send(kDevkitModelBefore, json::object());
  CHECK(a["error"] == "not_now");
  CHECK(a.dump().find("could not be read") != std::string::npos);
  p.devkit.models.shown->why = DevkitFault::None;
  a = p.send(kDevkitModelBefore, json::object());
  CHECK(a.dump().find("no model before") != std::string::npos);

  // With none shown yet, Next shows the first and Previous has nothing to go by.
  p.devkit.models.shown.reset();
  CHECK(p.send(kDevkitModelBefore, json::object())["error"] == "not_now");
  CHECK(way("piece/all")["error"] == "invalid_value");
  CHECK(way("turn/left")["error"] == "not_now");
  CHECK(p.send(kDevkitModelAfter, json::object())["ok"] == true);
  CHECK(p.send(kDevkitAgree, {{"on", false}})["ok"] == true);
  CHECK_FALSE(p.space.take_devkit_model().has_value());  // taken back with the agreement
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  CHECK(p.send(kDevkitModelAfter, json::object())["ok"] == true);
  CHECK(p.space.take_devkit_model() == DevkitModelAsk{40, std::nullopt, 0, 0});
  p.devkit.models.first.reset();
  CHECK(p.send(kDevkitModelAfter, json::object())["error"] == "not_now");
}

TEST_CASE("devkit: each view of a model is a revision of its own") {
  using Given = Space::TileGiven;
  Page p;
  const auto revision = [&](std::uint64_t now) {
    std::uint32_t out = 0;
    for (const std::string& f : p.frames(now)) {
      const json frame = json::parse(f);
      if (frame["topic"] == json(kDevkitSheets[4])) out = frame["body"]["rev"].get<std::uint32_t>();
    }
    return out;
  };
  const auto asked = [&](std::uint64_t rev, std::uint64_t reply) {
    return p.space.tile(json{{"v", 1}, {"t", "tile"}, {"space", "eldennet"}, {"map", kDevkitSheets[4]},
                             {"kind", "image"}, {"rev", rev}, {"level", 3}, {"x", 1}, {"y", 0}}.dump(),
                        p.facts, reply);
  };
  p.space.watched(sub(kDevkitModels));
  p.space.watched(sub(kDevkitSheets[4]));
  CHECK(revision(1'000) == 0);
  REQUIRE(p.send(kDevkitAgree, {{"on", true}})["ok"] == true);
  CHECK(revision(1'100) == 1);
  CHECK(asked(1, 5) == Given::Later);
  const auto tiles = p.space.take_devkit_tiles();
  REQUIRE(tiles.size() == 1);
  CHECK(tiles[0] == DevkitTileAsked{5, {DevkitSheet::Model, 3, 1, 0}});
  p.devkit.models.views = 2;  // turned
  CHECK(asked(1, 6) == Given::Stale);
  CHECK(revision(1'200) == 2);
  CHECK(asked(2, 7) == Given::Later);
  p.devkit.models.shown->ask.piece = 9;  // nothing to draw
  CHECK(revision(1'300) == 3);
  CHECK(asked(3, 8) == Given::None);
  p.devkit.models.shown->ask.piece = 1;
  p.devkit.models.views = 3;
  CHECK(revision(1'400) == 4);
  REQUIRE(p.send(kDevkitAgree, {{"on", false}})["ok"] == true);
  CHECK(revision(1'500) == 5);
  CHECK(asked(5, 9) == Given::None);
}
