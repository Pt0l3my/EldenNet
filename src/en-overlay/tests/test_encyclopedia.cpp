// SPDX-License-Identifier: MIT
// The Encyclopedia's page data (proposal 0015 §5, §9; O234; encyclopedia.hpp): the list and a record's document in the
// reader's words, that nothing still to come is in either with the switch off, and the switch itself. Invented data.
#include <doctest.h>

#include <map>
#include <string>
#include <vector>

#include "en/overlay/encyclopedia.hpp"
#include "en/overlay/space.hpp"

using namespace en::overlay;
namespace proto = en::proto;
using json = nlohmann::json;

namespace {

// A record's number, as its addresses have it.
std::string number(std::string_view id) { return std::to_string(proto::book_number(id)); }
const std::string kFord = "encyclopedia.record/1." + number("place.gully_ford");

// As the core gives it with the whole book on: a place with a line to come, one that waits whole, and a person.
proto::Book whole_book() {
  proto::Book b;
  proto::BookRecord bridge;
  bridge.id = "place.toll_bridge";
  bridge.kind = "place";
  bridge.title = "The toll bridge";
  bridge.themes = {"trade", "travel"};
  bridge.regions = {"The low road"};
  bridge.lines = {{"A stone bridge crosses the gully.", false}, {"A drowned carter walks it at night.", true}};
  bridge.later = {{"Grey ash lies on the bridge.", false}, {"The carter has gone.", true}};
  bridge.see = {{"place.gully_ford", "The gully ford"}, {"person.stranger", "The waiting stranger"}};
  proto::BookRecord ford;
  ford.id = "place.gully_ford";
  ford.kind = "place";
  ford.title = "The gully ford";
  ford.themes = {"danger"};
  ford.regions = {"The far field"};
  ford.later = {{"A ford has opened.", false}};
  ford.see = {{"place.toll_bridge", "The toll bridge"}};
  proto::BookRecord stranger;
  stranger.id = "person.stranger";
  stranger.kind = "person";
  stranger.title = "The waiting stranger";
  stranger.themes = {"travel"};
  stranger.lines = {{"A stranger waits by the road.", false}};
  stranger.person = "test_stake";
  b.records = {ford, bridge, stranger};
  return b;
}

CharacterFacts people() {
  CharacterFacts c;
  ProfileRow r;
  r.key = "persona.test_stake";
  r.name = "Stake";
  c.rows.push_back(r);
  return c;
}

// Everything a text could give away of what is still to come.
void holds_nothing_locked(const std::string& text) {
  for (const char* word : {"ash", "opened", "gully ford", "gully_ford", "has gone", "Danger", "far field", "Later", "later"}) {
    CHECK_MESSAGE(text.find(word) == std::string::npos, word);
  }
}

}  // namespace

TEST_CASE("encyclopedia: the list is by kind in the reader's words, and its search sees open lines alone") {
  const json b = book_list_body(whole_book(), 2, false);
  REQUIRE(b["rows"].size() == 2);
  const json& bridge = b["rows"][0];
  CHECK(bridge["id"] == "2." + number("place.toll_bridge"));
  CHECK(bridge["title"] == "The toll bridge");
  CHECK(bridge["kind"] == "Places");
  CHECK(bridge["themes"] == json::array({"Trade", "Travel"}));
  CHECK(bridge["regions"] == json::array({"The low road"}));
  CHECK(bridge["words"] == "A stone bridge crosses the gully. A drowned carter walks it at night.");
  CHECK(b["rows"][1]["kind"] == "People");
  // A row's second line is what it is about, as the foot of its text gives it: the kind stands over it as a heading.
  CHECK(b["columns"][1]["id"] == "about");
  CHECK(bridge["about"] == "Trade, Travel \xC2\xB7 The low road");
  holds_nothing_locked(b.dump());

  const json w = book_list_body(whole_book(), 2, true);
  REQUIRE(w["rows"].size() == 3);
  CHECK(w["rows"][0]["title"] == "The gully ford");
  CHECK(w["rows"][0]["later"] == "Later");  // all of it is still to come
  CHECK(w["rows"][0]["words"] == "");       // and the search sees none of its text
  CHECK_FALSE(w["rows"][1].contains("later"));
  CHECK(w["columns"][0]["tag"] == "later");
  CHECK_FALSE(b["columns"][0].contains("tag"));
  // Every kind the content has a heading for.
  for (const char* kind : {"place", "person", "people", "beast", "power", "custom", "thing", "material", "event"}) {
    CHECK_FALSE(book_kind_words(kind).empty());
  }
  CHECK(book_kind_words("rumour").empty());
}

TEST_CASE("encyclopedia: where each typed word is searched by itself, a row brings each of its words once") {
  proto::Book b;
  proto::BookRecord r;
  r.id = "thing.jar";
  r.kind = "thing";
  r.title = "The jar, the jar";
  r.themes = {"craft"};
  r.lines = {{"The jar (a Jar-Bairn's) stands - by the road.", false},
             {"\"The ROAD\" is Kal\xC3\xA9's; a jar's word, by the road...", true}};
  b.records = {r};
  const json row = book_list_body(b, 1, false, true)["rows"][0];
  CHECK(row["words"] == "The jar a Jar-Bairn's stands by road is Kal\xC3\xA9's jar's word");
  CHECK(row["title"] == "The jar, the jar");  // what a reader sees is whole
  CHECK(book_list_body(b, 1, false)["rows"][0]["words"] == r.lines[0].text + " " + r.lines[1].text);

  // Which of the two goes over hangs on the GraceUI that is there.
  MemoryFacts memory;
  memory.loaded = true;
  memory.journeys.emplace_back();
  memory.journeys.back().journey = 1;
  memory.journeys.back().book = b;
  SpaceFacts facts;
  facts.memory = &memory;
  const std::map<std::uint32_t, bool> versions = {{kSearchByWord - 1, false}, {kSearchByWord, true}, {3u << 12, true}};
  CHECK(kSearchByWord == 2u * 4096 + 201);  // 0.2.201
  for (const auto& [version, once] : versions) {
    Space space;
    facts.graceui = version;
    space.watched(R"({"v":1,"t":"sub","space":"eldennet","id":0,"topic":"encyclopedia/1"})");
    std::vector<std::string> frames;
    space.collect(facts, 1000, frames);
    REQUIRE(frames.size() == 1);
    CHECK((json::parse(frames[0])["body"]["rows"][0]["words"] == row["words"]) == once);
  }
}

TEST_CASE("encyclopedia: a list too long for a frame keeps every row, and the longest texts give up their ends") {
  const auto size = [](const json& b) { return b.dump().size(); };
  // 300 records: every third with a long text of two-byte letters, the others with a short one.
  const auto book = [](std::size_t long_words) {
    proto::Book b;
    for (int i = 0; i < 300; ++i) {
      proto::BookRecord r;
      r.id = "thing.stone_" + std::to_string(i);
      r.kind = "thing";
      r.title = "Stone " + std::to_string(i);
      r.themes = {"craft"};
      std::string text = "First words of it.";
      for (std::size_t n = 0; i % 3 == 0 && n < long_words; ++n) text += " \xC3\xA9\xC3\xA9\xC3\xA9";
      r.lines = {{text + " The end.", false}};
      b.records.push_back(std::move(r));
    }
    return b;
  };
  const json fits = book_list_body(book(250), 1, false);
  CHECK(size(fits) < kBookListBytes);
  CHECK(fits["rows"][0]["words"].get<std::string>().find("The end.") != std::string::npos);

  const json over = book_list_body(book(1000), 1, false);  // 700 KB of text
  CHECK(size(over) <= kBookListBytes);
  REQUIRE(over["rows"].size() == 300);
  const std::string cut = over["rows"][0]["words"];
  CHECK(cut.size() > 1000);
  CHECK(cut.substr(0, 19) == "First words of it. ");
  CHECK(cut.substr(cut.size() - 7) == " \xC3\xA9\xC3\xA9\xC3\xA9");           // a whole word is its last
  CHECK(over["rows"][1]["words"] == "First words of it. The end.");  // a short text loses nothing
}

TEST_CASE("encyclopedia: a record is its open lines, hearsay apart, what it is of, and its links") {
  const CharacterFacts c = people();
  const json r = book_record_body(whole_book(), 1, number("place.toll_bridge"), false, &c);
  CHECK(r["title"] == "The toll bridge");
  const json expected = json::array({
      {{"paragraph", json::array({{{"text", "A stone bridge crosses the gully."}}})}},
      {{"heading", "What people say"}, {"level", 2}},
      {{"paragraph", json::array({{{"text", "A drowned carter walks it at night."}}})}},
      {{"note", json::array({{{"text", "Trade, Travel \xC2\xB7 The low road"}}})}},
      {{"heading", "See also"}, {"level", 2}},
      {{"list", json::array({json::array({{{"text", "The waiting stranger"}, {"doc", "1." + number("person.stranger")}}})})},
       {"ordered", false}},
  });
  CHECK(r["blocks"] == expected);
  holds_nothing_locked(r.dump());
  // A record that waits whole is not there, by its address either; nor is one the book has not.
  CHECK(book_record_body(whole_book(), 1, number("place.gully_ford"), false, &c).empty());
  CHECK(book_record_body(whole_book(), 1, number("place.none"), true, &c).empty());
  // A record is asked for by its number alone, and no address holds the file's own word for one (SP9).
  CHECK(book_record_body(whole_book(), 1, "place.toll_bridge", true, &c).empty());
  CHECK(book_list_body(whole_book(), 1, true).dump().find("gully_ford") == std::string::npos);
  CHECK(number("place.toll_bridge") == "2639709113");  // the same in every version

  const json w = book_record_body(whole_book(), 1, number("place.toll_bridge"), true, &c);
  // With the whole book open each record says so first; the list, seen beside it, says nothing of it.
  CHECK(w["blocks"][0]["note"][0]["text"] ==
        "The whole book is open: it may tell of what your journey has not come to yet.");
  CHECK(w["blocks"][4]["heading"] == "Later in the story");
  CHECK(w["blocks"][5]["paragraph"][0]["text"] == "Grey ash lies on the bridge.");
  CHECK(w["blocks"][6]["paragraph"][0]["text"] == "People say: The carter has gone.");
  CHECK(w["blocks"].back()["list"].size() == 2);

  // A person leads to their row under Characters, and only where that list has one.
  proto::Book met = whole_book();
  met.records[2].person_open = true;
  const json p = book_record_body(met, 1, number("person.stranger"), false, &c);
  const json link = p["blocks"].back()["list"][0][0];
  CHECK(link == json{{"text", "Stake, under Characters"}, {"doc", "persona.test_stake"}, {"page", "characters.named"}});
  CHECK(book_record_body(whole_book(), 1, number("person.stranger"), false, nullptr)["blocks"].back().contains("note"));

  // Until their own words are open the link would say who is behind a look, so there is none, unless the list says the
  // same name.
  const auto linked = [&](std::string_view title, std::string_view listed) {
    proto::Book b = whole_book();
    b.records[2].title = title;
    CharacterFacts there = people();
    there.rows[0].name = listed;
    return book_record_body(b, 1, number("person.stranger"), false, &there)["blocks"].back().contains("list");
  };
  CHECK_FALSE(linked("Stake", "the waiting stranger"));
  CHECK_FALSE(linked("The waiting stranger", "the stranger"));
  CHECK(linked("Stake", "Stake"));
  CHECK(linked("Stake", "Stake, Warden of the Ford"));
  CHECK(linked("Oak-Stake", "Oak Stake"));
}

TEST_CASE("encyclopedia: the book is asked for once a journey is watched, and the switch hides again at once") {
  Space space;
  SpaceFacts f;
  MemoryFacts m;
  m.loaded = true;
  m.current = 1;
  m.journeys.emplace_back();
  m.journeys.back().journey = 1;
  m.journeys.back().current = true;
  f.memory = &m;
  for (const std::string& topic : std::vector<std::string>{"encyclopedia/1", kFord, "encyclopedia.state", "encyclopedia/7"}) {
    space.watched(json{{"v", 1}, {"t", "sub"}, {"space", "eldennet"}, {"id", 0}, {"topic", topic}}.dump());
  }
  const auto bodies = [&](std::uint64_t now) {
    std::vector<std::string> frames;
    space.collect(f, now, frames);
    std::map<std::string, json> out;
    for (const std::string& text : frames) {
      const json frame = json::parse(text);
      if (frame["t"] == "state" && frame["topic"].get<std::string>().rfind("encyclopedia", 0) == 0) {
        out[frame["topic"].get<std::string>()] = frame["body"];
      }
    }
    return out;
  };
  // Nothing of the book before it is made: the switch's state alone.
  CHECK(bodies(1000) == std::map<std::string, json>{{"encyclopedia.state", json{{"whole", false}}}});
  const std::vector<MemoryRequest> asked = space.take_memory_requests();
  REQUIRE(asked.size() == 1);  // the list and a record want the one book, and there is no seventh journey
  CHECK(asked[0].kind == MemoryRequest::Kind::Book);
  CHECK(asked[0].journey == 1);

  // The facts hold the whole book, as when the switch has just gone off: the pages still show nothing to come.
  m.journeys.back().book = whole_book();
  auto then = bodies(2000);
  REQUIRE(then.size() == 1);
  holds_nothing_locked(then.at("encyclopedia/1").dump());

  const auto press = [&](const json& args) {
    const json cmd{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 7}, {"name", "encyclopedia.whole"}, {"args", args}};
    return json::parse(space.command(cmd.dump(), f));
  };
  CHECK(press(json{{"on", "yes"}})["error"] == "invalid_value");
  CHECK_FALSE(space.book_whole());
  CHECK_FALSE(press(json{{"on", true}}).contains("error"));
  CHECK(space.book_whole());
  const auto changes = space.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].key == "encyclopedia.whole");
  CHECK(changes[0].value == json(true));
  auto on = bodies(3000);
  CHECK(on.size() == 3);  // the state, the list and the record that had waited
  CHECK_FALSE(press(json{{"on", false}}).contains("error"));
  // The record that waits whole is taken back too: GraceUI's server holds a topic's newest body.
  auto off = bodies(4000);
  REQUIRE(off.size() == 3);
  holds_nothing_locked(off.at("encyclopedia/1").dump());
  CHECK(off.at(kFord) == json::object());
  CHECK(bodies(5000).empty());
}
