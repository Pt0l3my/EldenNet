// The dashboard with the game closed (saved.hpp; off_game.toml; proposal 0014 §6, §7): the saved characters' table, the
// scope that chooses one, the last game's log, and the space's words and commands while there is no game.
#include <algorithm>
#include <doctest.h>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "en/overlay/space.hpp"
#include "graceui.h"
#include "saved_fixture.hpp"

using namespace en::overlay;
using nlohmann::json;
using en::overlay::test::saved_fixture;
using en::overlay::test::saved_memory_fixture;
using en::overlay::test::saved_rows;
using State = en::proto::db::SavedCharacter::State;

namespace {

std::string sub(std::string_view topic, std::string_view t = "sub") {
  return json{{"v", 1}, {"t", t}, {"space", "eldennet"}, {"topic", topic}}.dump();
}
json answered(const std::string& frame) { return json::parse(frame); }
std::string cmd(std::string_view name, json args) {
  return json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 7}, {"name", name}, {"args", std::move(args)}}.dump();
}

// As the DLL fills them off game: the core never leaves its start, no build is known, and calls may go.
SpaceFacts closed(const SavedFacts& saved, const MemoryFacts* memory = nullptr) {
  SpaceFacts f;
  f.version = {0, 1, 0};
  f.graceui = GRACEUI_VERSION_PACK(0, 2, 12);
  f.init = en::proto::watch::InitState::Ready;
  f.logger = true;
  f.gate_open = true;
  f.saved = &saved;
  f.memory = memory;
  return f;
}

}  // namespace

TEST_CASE("saved: the last game's log is its newest lines since its start, and names the build it ran on") {
  const std::string log =
      "ELDENNET boot pid=1 t=2\nELDENNET gate result=passed game=1.1.1.0 ms=9 t=9\nELDENNET old t=99\n"
      "something else\n"
      "[2026-03-09 01:02:05.040] ELDENNET boot pid=2 t=3\r\n"
      "[2026-03-09 01:02:05.045] ELDENNET gate result=passed game=2.0.0.1 ms=8 t=8\r\nELDENNET a k=v t=10\r\n"
      "ELDENNET b t=x\r\nELDENNET c t=12";
  LastGame g = last_game(log, 30);
  CHECK(g.build == "2.0.0.1");
  REQUIRE(g.lines.size() == 5);
  CHECK(g.lines[0] == std::pair<std::uint64_t, std::string>{3, "boot pid=2"});
  CHECK(g.lines[2] == std::pair<std::uint64_t, std::string>{10, "a k=v"});
  CHECK(g.lines[3] == std::pair<std::uint64_t, std::string>{0, "b t=x"});  // no time of its own: said as it stands
  CHECK(g.lines[4] == std::pair<std::uint64_t, std::string>{12, "c"});

  g = last_game(log, 2);
  REQUIRE(g.lines.size() == 2);
  CHECK(g.lines[0].second == "b t=x");
  CHECK(g.build == "2.0.0.1");  // read, though its line is no longer among the newest

  // Many lines: the newest alone are kept, in order. A log older than the build's word names none.
  std::string many = "ELDENNET boot t=1\nELDENNET gate result=passed ms=1 t=1\n";
  for (int i = 2; i < 5000; ++i) many += "ELDENNET n i=" + std::to_string(i) + " t=" + std::to_string(i) + "\n";
  g = last_game(many, 30);
  CHECK(g.build.empty());
  REQUIRE(g.lines.size() == 30);
  CHECK(g.lines.front().first == 4970);
  CHECK(g.lines.back().second == "n i=4999");
  CHECK(last_game("", 30).lines.empty());
}

TEST_CASE("saved: Home lists every live file, with why one is not opened, and only what is sure of it") {
  const json b = saved_body(saved_rows());
  REQUIRE(b["columns"].size() == 5);
  REQUIRE(b["rows"].size() == 4);
  CHECK(b["rows"][0] == json{{"id", "c0"},          {"slot", "Slot 1"},
                             {"journey", "Journey 2"}, {"time", play_clock(9'600'000)},
                             {"played", "27 November 2026, 14:05"}, {"now", "Shown now"}});
  CHECK_FALSE(b["rows"][1].contains("now"));
  CHECK(b["rows"][2]["now"] == "Opens after you next play it");
  CHECK_FALSE(b["rows"][2].contains("journey"));
  CHECK_FALSE(b["rows"][2].contains("time"));
  CHECK(b["rows"][3]["now"] == "Cannot be read");
  CHECK(saved_body(SavedFacts{})["rows"] == json::array());
  SavedFacts undated = saved_rows();
  undated.rows[0].played = {};  // the file's time could not be read: nothing is said of it, never a first of January
  const json without = saved_body(undated);
  CHECK_FALSE(without["rows"][0].contains("played"));
}

TEST_CASE("saved: the scope offers the open character's journeys, then each other that opens, under a name good once") {
  SavedFacts f = saved_rows();
  MemoryFacts m = *saved_memory_fixture();
  json b = saved_scope(f, &m);
  CHECK(b["current"] == "2");
  REQUIRE(b["choices"].size() == 3);
  CHECK(b["choices"][0] == json{{"id", "2"}, {"label", "Slot 1 · Journey 2"}});
  CHECK(b["choices"][1] == json{{"id", "1"}, {"label", "Slot 1 · Journey 1"}});
  CHECK(b["choices"][2] == json{{"id", "c1-1"}, {"label", "Slot 4 · Journey 1"}});

  // The other one chosen: until its journeys are here it stands as itself, chosen, under the new count.
  CHECK(saved_pick(f, "named.journey/c1-1") == 1u);
  f.shown = 1;
  f.opened = 2;
  b = saved_scope(f, nullptr);
  CHECK(b["current"] == "c1-2");
  REQUIRE(b["choices"].size() == 2);
  CHECK(b["choices"][0]["id"] == "c0-2");
  CHECK(b["choices"][1]["id"] == "c1-2");
  // Whoever still watches the old name, or the one shown, asks for nothing.
  CHECK_FALSE(saved_pick(f, "named.journey/c1-1"));
  CHECK_FALSE(saved_pick(f, "named.journey/c1-2"));
  CHECK_FALSE(saved_pick(f, "named.journey/c0-1"));
  CHECK(saved_pick(f, "events/c0-2") == 0u);
  // Nor does a journey, a file that does not open, a row that is none, or a name of another shape.
  for (const char* t : {"named.journey/2", "named.journey/c2-2", "named.journey/c3-2", "named.journey/c9-2", "named.journey/c-2",
                        "named.journey/c0", "named.journey/c0-", "named.journey/c0-2x", "named.journey/x0-2", "journeys", "saved",
                        "named.journey/", "named.journey/c99999999999999999999-2"}) {
    CAPTURE(t);
    CHECK_FALSE(saved_pick(f, t));
  }

  // What the lamp's panel says of the one shown, on every page.
  CHECK(saved_shown(f) == "Slot 4, last played 20 November 2026, 21:40");
  f.rows[1].played = {};
  CHECK(saved_shown(f) == "Slot 4");

  // None that opens, and none at all: no choice, and GraceUI draws no chooser.
  f.rows = {SavedRow{1, 1, 0, {}, State::Newer}};
  f.shown.reset();
  CHECK(saved_scope(f, nullptr) == json{{"choices", json::array()}});
  CHECK(saved_shown(f).empty());
  CHECK(saved_scope(SavedFacts{}, nullptr) == json{{"choices", json::array()}});
}

TEST_CASE("saved: a view that watches another character's member asks for it once, and the pages follow") {
  SavedFacts saved = saved_rows();
  Space s;
  SpaceFacts f = closed(saved, saved_memory_fixture());
  std::vector<std::string> frames;
  s.watched(sub("journeys"));
  s.watched(sub("named.journey/2"));
  s.collect(f, 0, frames);
  CHECK(frames.size() == 2);
  CHECK_FALSE(s.take_pick());

  s.unwatched(sub("named.journey/2", "unsub"));
  s.watched(sub("named.journey/c1-1"));
  s.collect(f, 1000, frames);
  CHECK(s.take_pick() == 1u);
  CHECK_FALSE(s.take_pick());

  // The DLL opens it: nothing is asked again while the view still watches the old name, and the scope moves on.
  saved.shown = 1;
  saved.opened = 2;
  f.memory = nullptr;
  frames.clear();
  s.collect(f, 2000, frames);
  CHECK_FALSE(s.take_pick());
  REQUIRE(frames.size() == 1);
  CHECK(json::parse(frames[0])["body"]["current"] == "c1-2");
  // In the game the same watch is a member nobody has, and asks for nothing.
  f.saved = nullptr;
  s.collect(f, 3000, frames);
  CHECK_FALSE(s.take_pick());
}

TEST_CASE("saved: with the game closed the pages say so, and nothing of a start, a session or a talk key") {
  Space s;
  const SpaceFacts f = closed(saved_fixture(), saved_memory_fixture());
  const json status = s.body("status", f);
  CHECK(status["word"] == "Game closed");
  CHECK_FALSE(status.contains("ai_paused"));
  CHECK(status["sentence"].get<std::string>().find("Shown now: Slot 1, last played 27 November 2026, 14:05.") !=
        std::string::npos);
  CHECK(status["sentence"].get<std::string>().find("write your notes on characters") != std::string::npos);
  const json system = s.body("system.status", f);
  CHECK(system["items"].back() == json{{"label", "Game build, last played"}, {"value", "3.14.15.0"}});
  // Its parts in one line, in words that count one as one.
  REQUIRE(system["checks"].size() == 1);
  SpaceFacts alone = f;
  alone.graceui = 0;
  const json one = s.body("system.status", alone);
  CHECK(one["checks"] == json::array({json{{"label", "Its one part passes"}, {"state", "pass"}}}));
  CHECK(one["passed"]["checks"].size() == 1);
  SpaceFacts both = f;
  both.graceui = GRACEUI_VERSION_PACK(0, 2, 12);
  CHECK(s.body("system.status", both)["checks"][0]["label"] == "All 2 parts pass");
  const json report = s.body("report", f);
  for (const json& body : {status, system, report, s.body("wizard", f), s.body("errors", f), s.body("space.state", f)}) {
    const std::string text = body.dump();
    for (const char* never : {"This session", "Starting", "Anti-cheat", "launcher", "Offline and solo", "Pause AI",
                              "Reading the game", "Load a character", "EldenNet on this game"}) {
      CAPTURE(never);
      CHECK(text.find(never) == std::string::npos);
    }
  }
  // The report holds the last game's log, not the dashboard's own.
  s.log_line("off_game state=open", 95, LogLevel::Info);
  const json log = s.body("report", f)["parts"].back();
  CHECK(log["label"] == "The last game's log");
  const std::string lines = log["fields"][0]["value"].get<std::string>();
  CHECK(lines.find("tripped group=camera") != std::string::npos);
  CHECK(lines.find("off_game") == std::string::npos);
  // Before the first play there is none: its own, then.
  const SavedFacts none;
  CHECK(s.body("report", closed(none)).dump().find("off_game") != std::string::npos);
}

TEST_CASE("saved: the memory pages say why there is nothing to show with the game closed") {
  const Space s;
  const auto words = [&](const SpaceFacts& f) {
    const json b = s.body("space.state", f);
    CHECK_FALSE(b["greyed"].contains("history.world"));
    CHECK_FALSE(b.contains("settings"));
    return b["greyed"].value("history.memories", "");
  };
  SavedFacts saved;
  CHECK(words(closed(saved)).find("No saved character yet") == 0);
  saved = saved_rows();
  CHECK(words(closed(saved)) == "Opening this character's memories.");
  CHECK(words(closed(saved, saved_memory_fixture())).empty());
  saved.shown.reset();
  CHECK(words(closed(saved)).find("None of your saved characters opens now") == 0);
}

TEST_CASE("saved: the self-test runs with the game closed, and First light leaves out the steps the game has") {
  const SavedFacts saved;
  AiFacts ai;
  ai.files = AiFiles::Ready;
  AiProvider p;
  p.id = "at-home";
  p.key = AiKey::NotNeeded;
  ai.providers.push_back(p);
  AiSlot talk;
  talk.slot = "dialogue";
  talk.provider = "at-home";
  talk.model = "talker";
  talk.healthy = true;
  ai.slots.push_back(talk);
  SpaceFacts f = closed(saved);
  f.ai = &ai;
  Space s;
  CHECK(s.body("ai.status", f)["sentence"] == "Dialogue is ready for when you play. Try every job checks every provider now.");
  CHECK(answered(s.command(cmd("selftest.run", json::object()), f))["ok"] == true);
  const auto asked = s.take_requests();
  REQUIRE(asked.size() == 1);
  CHECK(asked[0].kind == AiRequest::Kind::SelfTest);
  SpaceFacts game = f;  // the same facts in the game are a start under way
  game.saved = nullptr;
  CHECK(answered(s.command(cmd("selftest.run", json::object()), game))["error"] == "not_now");

  const auto press = [&](std::string_view step, std::string_view go) {
    return answered(s.command(cmd("wizard.step", {{"step", step}, {"go", go}}), f));
  };
  CHECK(press("notices", "next")["ok"] == true);
  CHECK(s.body("wizard", f)["step"] == "provider");
  CHECK(press("provider", "back")["ok"] == true);
  CHECK(s.body("wizard", f)["step"] == "notices");
  CHECK(press("notices", "next")["ok"] == true);
  CHECK(press("provider", "next")["ok"] == true);
  CHECK(press("selftest", "skip")["ok"] == true);
  const json b = s.body("wizard", f);
  CHECK(b["step"] == "ready");
  CHECK(b["done"] == json::array({"notices", "provider"}));
  CHECK(b["checks"].size() == 3);
  CHECK(b["sentence"].get<std::string>().find("Start the game and walk up to somebody") == 0);
  CHECK(press("ready", "back")["ok"] == true);
  CHECK(s.body("wizard", f)["step"] == "selftest");
}

TEST_CASE("saved: the pages with the game closed leave out what the game alone has, and every body they draw is there") {
  const json game = json::parse(space_pages());
  const json off = json::parse(off_game_pages());
  std::set<std::string> ids;
  for (const json& p : off["pages"]) ids.insert(p["id"].get<std::string>());
  for (const char* gone : {"system.performance", "system.traces", "history.world", "tools.monitor", "tools.workshop"}) {
    CAPTURE(gone);
    CHECK_FALSE(ids.contains(gone));
  }
  // Only here (test_devkit.cpp).
  for (const char* here : {"tools.devkit", "tools.texts", "tools.map", "tools.pictures", "tools.models"}) CHECK(ids.erase(here) == 1);
  CHECK(ids.size() + 5 == game["pages"].size());
  for (const char* never : {"memory.forget_npc", "memory.forget_journey", "pools.prebake", "ai.pause", "recording.set"}) {
    CAPTURE(never);
    CHECK(std::find(off["commands"].begin(), off["commands"].end(), json(never)) == off["commands"].end());
  }
  // The settings' shortcuts alone: Pause AI has nothing to pause.
  REQUIRE(off["quick"].size() == 10);
  CHECK(off["quick"].back() == json{{"key", "enabled"}});
  for (const json& q : off["quick"]) CHECK_FALSE(q.contains("command"));
  CHECK(off["scope"]["label"] == "Saved character");
  // First light's tabs are the steps it stands on here.
  json setup;
  for (const json& p : off["pages"]) {
    if (p["id"] == "setup") setup = p;
  }
  REQUIRE(setup.is_object());
  std::vector<std::string> steps;
  for (const json& t : setup["tabs"]) steps.push_back(t["id"].get<std::string>());
  CHECK(steps == std::vector<std::string>{"notices", "provider", "selftest", "ready"});
  CHECK(setup["flow"]["optional"] == json::array({"provider", "selftest"}));
}
