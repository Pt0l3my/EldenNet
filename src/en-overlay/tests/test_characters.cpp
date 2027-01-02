// The Characters pages and the profile editor in EldenNet's space (characters.hpp, space.hpp; PAGES §4.6.4, NPC §4.7,
// S7.2.b; GraceUI's D215 to D218 and D221), in every build: the page data (the master list, the two families, the
// editor block, the slow and sensitive marks), the bodies from invented facts (the list, a general profile of first-meeting
// fields alone, the editor's document over the player's layer), the commands checked at the one entry point and handed
// to the DLL, their answers later with their reply handles (a check's messages, a refused save, a conflict, a save's
// chosen row, a draft's proposals), what is published and when, and the spoiler golden: nothing a projection does not
// publish reaches a view (PAGES §3; GraceUI's invariants 1 and 2).
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "characters_fixture.hpp"
#include "en/overlay/memory.hpp"
#include "memory_fixture.hpp"
#include "types_fixture.hpp"
#include "en/overlay/space.hpp"

using namespace en::overlay;
using nlohmann::json;

namespace {

std::string cmd(std::string_view name, const json& args, int id = 9) {
  return json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", id}, {"name", name}, {"args", args}}.dump();
}

std::string sub(std::string_view topic) {
  return json{{"v", 1}, {"t", "sub"}, {"space", "eldennet"}, {"id", 0}, {"topic", topic}}.dump();
}

std::string unsub(std::string_view topic) {
  return json{{"v", 1}, {"t", "unsub"}, {"space", "eldennet"}, {"id", 0}, {"topic", topic}}.dump();
}

SpaceFacts facts_with(const CharacterFacts* c) {
  SpaceFacts f;
  f.characters = c;
  return f;
}

json doc_of(const json& body, std::string_view id) {
  for (const json& f : body["fields"]) {
    if (f["id"] == std::string(id)) return f;
  }
  return json();
}

// Every string a body holds, for the spoiler golden.
void strings_of(const json& j, std::vector<std::string>& out) {
  if (j.is_string()) out.push_back(j.get<std::string>());
  if (j.is_array() || j.is_object()) {
    for (const json& v : j) strings_of(v, out);
  }
}

}  // namespace

TEST_CASE("characters: the page data: Named NPCs' master list, its families, the editor and the marks") {
  const json pages = json::parse(space_pages());
  const json* page = nullptr;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "characters.named") page = &p;
  }
  REQUIRE(page != nullptr);
  CHECK((*page)["increment"] == "0.2");
  CHECK((*page)["scoped"] == true);  // the journey is chosen at its top (O239)
  CHECK((*page)["master"]["topic"] == std::string(kNamedJourneyFamily));
  CHECK((*page)["master"]["unscoped"] == std::string(kNamedList));  // over the title, no journey to choose
  CHECK((*page)["master"]["detail"] == std::string(kNamedFamily));
  CHECK((*page)["master"]["key"] == "id");
  // Three tabs, each there only for a row it has something of: how they are is of the row and the journey, the others of
  // the row alone.
  REQUIRE((*page)["tabs"].size() == 3);
  const std::array<std::array<std::string, 3>, 3> tabs = {{{"how", std::string(kMetFamily), "sentence"},
                                                           {"profile", std::string(kNamedFamily), "items"},
                                                           {"notes", std::string(kProfilesFamily), "fields"}}};
  for (std::size_t i = 0; i < tabs.size(); ++i) {
    const json& tab = (*page)["tabs"][i];
    CHECK(tab["id"] == tabs[i][0]);
    CHECK(tab["shown_with"] == json{{"topic", tabs[i][1]}, {"field", tabs[i][2]}});
    CHECK(tab["sections"][0]["blocks"][0]["topic"] == tabs[i][1]);
  }
  for (const json& t : pages["topics"]) {
    if (t["id"] == std::string(kMetFamily)) CHECK(t["of"] == "both");
    if (t["id"] == std::string(kNamedFamily) || t["id"] == std::string(kProfilesFamily)) CHECK(t["of"] == "row");
  }
  const json& editor = (*page)["tabs"][2]["sections"][0]["blocks"][0];
  CHECK(editor["kind"] == "editor");
  CHECK(editor["topic"] == std::string(kProfilesFamily));
  CHECK(editor["editor"]["save"] == "profile.save");
  CHECK(editor["editor"]["draft"] == "profile.draft");
  CHECK(editor["editor"]["notes_max"] == 400);
  int families = 0;
  for (const json& t : pages["topics"]) families += t.value("family", false) ? 1 : 0;
  // named and profiles; NPC types' three (types_page.hpp); Docs' documents (docs.hpp); the memory pages' eight, the
  // journey graph's two and its step family (memory.hpp); AI › Payloads' payload; the Encyclopedia's list and record
  // (encyclopedia.hpp); and one person's recordings (samples.hpp)
  CHECK(families == 21);
  // The Journey's step details hold the player's and the NPCs' words and the memory job's (WHY§1126, GraceUI D368):
  // private, so they are drawn only in their own blocks (D274).
  // One memory whole is the memory job's words, and the last talk's lines (O282).
  int apart = 0;
  for (const json& t : pages["topics"]) {
    const std::string id = t.value("id", "");
    if (id == "journey.step" || id == "memory.one") apart += t.value("family", false) && t.value("private", false);
  }
  CHECK(apart == 2);
  CHECK(pages["slow_commands"] == json{"profile.draft", "logs.pack", "voice.add"});
  // The player's notes are saved, reset and restored on this PC alone (the owner's O112 (b)); a check and a draft write
  // nothing and stay open to a paired device, as Pause AI does (ai.pause). Workshop's recording.set writes to this PC's
  // disk, as debug.record_sessions does (D221), and so does a bug report saved in game (D263). A voice tried or a
  // recording heard sounds on this PC; and the bigger search model is fetched onto its disk (O284).
  CHECK(pages["sensitive_commands"] == json{"providers.add", "providers.remove", "providers.key", "profile.save",
                                            "profile.reset", "profile.restore", "recording.set", "memory.forget_npc",
                                            "memory.forget_journey", "memory.edit", "memory.delete", "memory.weigh", "report.save", "logs.open", "logs.pack",
                                            "voice.try", "voice.folder", "voice.hear", "voice.remove",
                                            "voice.add", "search.fetch", "search.stop", "search.remove"});
  CHECK(pages["file_commands"] == json{"voice.add"});  // a sound file of the player's own (O277)
  CHECK(pages["minor"] == 45);                         // the floor's (GraceUI 0.2.201, D543), on 1.44's to 1.8's marks
  for (const char* c : {"profile.check", "profile.save", "profile.reset", "profile.restore", "profile.draft"}) {
    CHECK(std::find(pages["commands"].begin(), pages["commands"].end(), c) != pages["commands"].end());
  }
  // Sensitive settings: EldenNet itself (turned off from another device, no device could turn it on), the developer
  // view, the recordings and the journey's pictures (what is written to this PC's disk, WHY§1130), where recordings and
  // sentences are sent to be spoken (O260), the bigger search model, which is fetched when it is picked (O284), and
  // nothing else (S11.4.e).
  std::vector<std::string> sensitive;
  const json description = json::parse(settings_description());
  for (const json& s : description["settings"]) {
    if (s.value("sensitive", false)) sensitive.push_back(s["key"]);
  }
  CHECK(sensitive == std::vector<std::string>{"enabled", "debug.panel", "debug.record_sessions", "journey.pictures",
                                              "voice.server", "memory.search_model"});
}

TEST_CASE("characters: the list and a general profile hold what a first meeting shows, in our labels") {
  const CharacterFacts* f = test::characters_fixture("title");
  const json list = Characters::list_body(f);
  REQUIRE(list["rows"].size() == 2);
  CHECK(list["rows"][0] == json{{"id", "persona.ferryman"}, {"name", "Old Bram"},
                                {"role", "A ferryman on the grey river"}, {"group", "Others who can talk"}});
  CHECK(list["columns"][0]["id"] == "name");
  // A name not told yet, or what a file calls them, is there for the search alone (O278): no column, no other body.
  CHECK(list["rows"][1]["name"] == "Ysolde");
  CHECK(list["rows"][1]["also"] == json::array({"Isaura", "the weaver"}));
  for (const json& c : list["columns"]) CHECK(c["id"] != "also");
  CHECK(Characters::general_body(f, "persona.weaver").dump().find("Isaura") == std::string::npos);
  CHECK(Characters::document_body(f, "persona.weaver").dump().find("Isaura") == std::string::npos);
  const json general = Characters::general_body(f, "persona.ferryman");
  REQUIRE(general["items"].size() == 5);
  CHECK(general["items"][0]["label"] == "What anyone sees of them");
  CHECK(general["items"][2]["value"] == "the river's moods; coins and what they buy; the weather over the water");
  CHECK(general["items"][3]["value"] == "Everyday, old idiom");
  CHECK(general["items"][4]["value"] == "Speaks of news that touches them or you");
  // The weaver has no news temperament: absent, never a placeholder.
  CHECK(Characters::general_body(f, "persona.weaver")["items"].size() == 4);
  // A title (O196) comes first, as its own item, and the name stays without it; with none, no item.
  CharacterFacts titled;
  titled.rows.push_back(test::ferryman());
  titled.rows[0].title = "the Boatman";
  const json with_title = Characters::general_body(&titled, "persona.ferryman");
  REQUIRE(with_title["items"].size() == 6);
  CHECK(with_title["items"][0] == json{{"label", "Title"}, {"value", "the Boatman"}});
  CHECK(Characters::list_body(&titled)["rows"][0]["name"] == "Old Bram");
  CHECK(general["items"][0]["label"] != "Title");
  // What it is (O193) follows the title, as a stranger sees it; with none, no item.
  titled.rows[0].what_they_are = "A boatman of the lower ford.";
  const json with_what = Characters::general_body(&titled, "persona.ferryman");
  REQUIRE(with_what["items"].size() == 7);
  CHECK(with_what["items"][1] == json{{"label", "What they are"}, {"value", "A boatman of the lower ford."}});
  // Before the content loads, an empty list; a key no row has, no body.
  CHECK(Characters::list_body(nullptr)["rows"].empty());
  CHECK(Characters::general_body(f, "persona.nobody").empty());
  CHECK(Characters::document_body(nullptr, "persona.ferryman").empty());
}

TEST_CASE("characters: a boss row is tagged \"Boss\" by its name as the rows give it; no tag column without one (D67)") {
  CharacterFacts f;
  f.rows.push_back(test::ferryman());
  const json plain = Characters::list_body(&f);
  CHECK(plain["columns"].size() == 2);  // absence is silent: no tag column, no tag, no chip on the name
  CHECK_FALSE(plain["columns"][0].contains("tag"));
  CHECK_FALSE(plain["rows"][0].contains("tag"));
  ProfileRow reeve = test::ferryman();
  reeve.key = "persona.millreeve";
  reeve.name = "The Mill Reeve";  // the first-meeting name until the game shows another (SP3)
  reeve.boss = true;
  f.rows.push_back(reeve);
  const json list = Characters::list_body(&f);
  REQUIRE(list["columns"].size() == 3);
  // The chip after the name (D360), and the tag kept as a drawer's column for a filter.
  CHECK(list["columns"][0] == json{{"id", "name"}, {"label", "Name"}, {"tag", "tag"}});
  CHECK(list["columns"][2] == json{{"id", "tag"}, {"label", "Tag"}, {"drawer", true}});
  REQUIRE(list["rows"].size() == 2);
  CHECK_FALSE(list["rows"][0].contains("tag"));
  CHECK(list["rows"][1]["tag"] == "Boss");
  CHECK(list["rows"][1]["name"] == "The Mill Reeve");
  CHECK(Characters::general_body(&f, "persona.millreeve") == Characters::general_body(&f, "persona.ferryman"));
}

TEST_CASE("characters: the list in groups: you, the people met on this journey, your own, everyone else (GR89's 10)") {
  const CharacterFacts* f = test::characters_fixture("world");
  const auto group_of = [&](const MemoryFacts& m, std::string_view key) {
    const json list = Characters::list_body(f, &m);
    for (const json& r : list["rows"]) {
      if (r["id"] == std::string(key)) return r["group"].get<std::string>();
    }
    return std::string("(none)");
  };
  const auto met = [](std::string persona, std::string name, std::uint32_t times) {
    MemberFacts m;
    m.persona = std::move(persona);
    m.name = std::move(name);
    m.met = times;
    return m;
  };
  MemoryFacts memory;
  memory.loaded = true;
  memory.current = 2;
  JourneyFacts before;
  before.journey = 1;
  before.members = {met("weaver", f->rows[4].name, 3)};
  JourneyFacts now;
  now.journey = 2;
  now.current = true;
  now.members = {met("ferryman", "Old Bram", 1), met("p70100", "Reed Cutter", 1)};
  memory.journeys = {before, now};
  // Of this journey alone: whoever was met on another one only is with everyone else.
  CHECK(group_of(memory, "persona.ferryman") == "People you have met");
  CHECK(group_of(memory, "persona.weaver") == "Others who can talk");
  CHECK(group_of(memory, "mine.p70100") == "People you have met");  // one of the player's own, once met on it
  CHECK(group_of(memory, "mine.p70200") == "People you have met");
  CHECK(group_of(memory, "tarnished") == "You");
  // The rows stand in the groups' order, by name in each, as the facts give them.
  std::vector<std::string> ids;
  const json list = Characters::list_body(f, &memory);
  for (const json& r : list["rows"]) ids.push_back(r["id"].get<std::string>());
  CHECK(ids == std::vector<std::string>{"tarnished", "persona.ferryman", "mine.p70100", "mine.p70200", "persona.weaver",
                                        "persona.lantern_keeper"});
  // Seen and never met, or met by a name the list does not have for them: the group tells nothing of it (SP5).
  memory.journeys[1].members[0].met = 0;
  CHECK(group_of(memory, "persona.ferryman") == "Others who can talk");
  memory.journeys[1].members[0].met = 2;
  memory.journeys[1].members[0].name = "The Drowned King";
  CHECK(group_of(memory, "persona.ferryman") == "Others who can talk");
  memory.journeys[1].members[0].name = "Old Bram of the Grey River";
  CHECK(group_of(memory, "persona.ferryman") == "People you have met");
  // Before a playthrough nobody of EldenNet's was met.
  memory.loaded = false;
  CHECK(group_of(memory, "persona.ferryman") == "Others who can talk");
}

TEST_CASE("characters: the list as a journey has it, and how each one met on it is (O239)") {
  const CharacterFacts* f = test::characters_fixture("world");
  const MemoryFacts* m = test::memory_fixture("world");
  const auto met_on = [&](std::string_view journey, const CharacterFacts* facts) {
    std::vector<std::string> out;
    const json body = Characters::journey_body(facts, m, journey);
    for (const json& r : body["rows"]) {
      if (r["group"] == "People you have met") out.push_back(r["id"].get<std::string>());
    }
    return out;
  };
  // The first journey met two, the second one of them. Whoever has a row stands on it; the ferry's warden, whom no
  // profile is of, has a line of their own. Everybody else is listed on every journey.
  CHECK(met_on("1", f) == std::vector<std::string>{"met.ferry_warden", "persona.lantern_keeper", "mine.p70200"});
  CHECK(met_on("2", f) == std::vector<std::string>{"persona.lantern_keeper", "mine.p70200"});
  const json first = Characters::journey_body(f, m, "1");
  CHECK(first["rows"].size() == f->rows.size() + 1);
  CHECK(first["rows"][1] == json{{"id", "met.ferry_warden"}, {"name", "Merrit of the Ferry"}, {"group", "People you have met"}});
  CHECK(Characters::journey_body(f, m, "2")["rows"].size() == f->rows.size());
  // No such journey, or none yet: no list, and the page draws the plain one.
  for (const char* none : {"3", "0", "01", "1x", "", "65537", "c1-1"}) {
    CAPTURE(none);
    CHECK(Characters::journey_body(f, m, none).empty());
  }
  CHECK(Characters::journey_body(f, nullptr, "1").empty());

  // How they are: whoever was met on that journey, on the row the list gives them, and nobody else (SP4, SP5).
  const auto how = [&](std::string_view member) { return Characters::met_body(f, m, member); };
  CHECK(how("2.persona.lantern_keeper")["sentence"].get<std::string>().rfind("Here now.", 0) == 0);
  CHECK(how("1.persona.lantern_keeper")["sentence"].get<std::string>().rfind("Alive when last met.", 0) == 0);
  CHECK(how("1.met.ferry_warden")["sentence"].get<std::string>().find("Met once") != std::string::npos);
  for (const char* none : {"2.met.ferry_warden", "1.met.lantern_keeper", "1.persona.ferry_warden", "1.persona.weaver",
                           "1.tarnished", "1.mine.p70200", "1.card.river_warden", "3.persona.lantern_keeper",
                           "persona.lantern_keeper", "1", "1.", ".persona.lantern_keeper", "1.met."}) {
    CAPTURE(none);
    CHECK(how(none).empty());
  }
  // Their line has nothing but how they are: no profile and no notes, so the page leaves those tabs out.
  CHECK(Characters::general_body(f, "met.ferry_warden").empty());
  CHECK(Characters::document_body(f, "met.ferry_warden").empty());

  // Met under a name the list does not have for them: a line of their own by that name, and their row, with everyone
  // else's, says nothing of how they are. The two are never told to be one person (SP5).
  CharacterFacts other = *f;
  other.rows.back().name = "A thin man with oil on his sleeves";
  CHECK(met_on("2", &other) == std::vector<std::string>{"met.lantern_keeper", "mine.p70200"});
  CHECK(Characters::met_body(&other, m, "2.persona.lantern_keeper").empty());
  CHECK(Characters::met_body(&other, m, "2.met.lantern_keeper")["sentence"].get<std::string>().rfind("Here now.", 0) == 0);
}

TEST_CASE("characters: how somebody is goes when a save is loaded in which they were not met (SP5)") {
  Space s;
  const CharacterFacts* people = test::characters_fixture("world");
  MemoryFacts lived = *test::memory_fixture("world");
  SpaceFacts f = facts_with(people);
  f.memory = &lived;
  std::vector<std::string> frames;
  s.watched(sub("met/1.persona.lantern_keeper"));
  // Never met, no such journey and nobody by that name are answered alike, once: nothing, so their tab goes at once.
  const std::vector<std::string> nothing = {"met/1.persona.weaver", "met/9.persona.weaver", "met/1.persona.nobody",
                                            "named/persona.nobody", "profiles/persona.nobody"};
  for (const std::string& topic : nothing) s.watched(sub(topic));
  s.collect(f, 0, frames);
  REQUIRE(frames.size() == 1 + nothing.size());
  std::vector<std::string> empty;
  for (const std::string& frame : frames) {
    const json j = json::parse(frame);
    if (j["topic"] == "met/1.persona.lantern_keeper") {
      CHECK(j["body"].contains("sentence"));
    } else {
      CHECK(j["body"] == json::object());
      empty.push_back(j["topic"]);
    }
  }
  std::sort(empty.begin(), empty.end());
  std::vector<std::string> wanted = nothing;
  std::sort(wanted.begin(), wanted.end());
  CHECK(empty == wanted);
  // Another save: the row is there still, and what the server holds of them is taken back, once.
  for (JourneyFacts& j : lived.journeys) j.members.clear();
  frames.clear();
  s.collect(f, 1000, frames);
  REQUIRE(frames.size() == 1);
  CHECK(json::parse(frames[0])["topic"] == "met/1.persona.lantern_keeper");
  CHECK(json::parse(frames[0])["body"].empty());
  frames.clear();
  s.collect(f, 2000, frames);
  CHECK(frames.empty());
}

TEST_CASE("characters: the editor's document: the four fields, null where left to the shipped profile, its state") {
  const CharacterFacts* f = test::characters_fixture("title");
  const json none = Characters::document_body(f, "persona.ferryman");
  CHECK(none["target"] == "persona.ferryman");
  CHECK(none["rev"] == 0);
  CHECK(none["saved"] == false);  // nothing to restore or reset yet
  CHECK(none["state"]["word"] == "Not written yet");
  CHECK(none["draft_help"].get<std::string>().find("cloud-one") != std::string::npos);
  CHECK_FALSE(none.contains("draft_blocked"));
  REQUIRE(none["fields"].size() == 5);
  for (const json& field : none["fields"]) {
    if (field["id"] == "own_limit" || field["id"] == "reply_words_max") continue;  // below
    CHECK(field["value"].is_null());
    CHECK(field["nullable"] == true);
  }
  CHECK(doc_of(none, "subjects")["reference"] ==
        json{"the river's moods", "coins and what they buy", "the weather over the water"});
  CHECK(doc_of(none, "register")["reference"] == "Everyday, old idiom");
  CHECK(doc_of(none, "register")["choices"].size() == 5);
  // Everybody's limit until the player gives them one of their own (the owner, 2027-01-02).
  CHECK(doc_of(none, "own_limit")["kind"] == "switch");
  CHECK(doc_of(none, "own_limit")["value"] == false);
  CHECK(doc_of(none, "reply_words_max")["value"] == 60);
  CHECK(doc_of(none, "reply_words_max")["reference"] == "60 words");
  CharacterFacts shorter = *f;
  shorter.reply_words = 45;
  CHECK(doc_of(Characters::document_body(&shorter, "persona.ferryman"), "reply_words_max")["value"] == 45);
  for (ProfileRow& r : shorter.rows) r.fields["reply_words_max"] = 20;
  CHECK(doc_of(Characters::document_body(&shorter, "persona.ferryman"), "own_limit")["value"] == true);
  CHECK(doc_of(Characters::document_body(&shorter, "persona.ferryman"), "reply_words_max")["value"] == 20);
  CHECK(doc_of(none, "instructions")["max_words"] == 35);
  const json mine = Characters::document_body(f, "persona.weaver");
  CHECK(mine["rev"] == 3);
  CHECK_FALSE(mine.contains("saved"));
  CHECK(mine["state"]["word"] == "Saved, with warnings");
  CHECK(mine["state"]["tone"] == "ember");
  CHECK(doc_of(mine, "instructions")["value"].is_string());
  CHECK(doc_of(mine, "subjects")["value"].size() == 2);
  CHECK(doc_of(mine, "register")["value"].is_null());
  const json world = Characters::document_body(test::characters_fixture("world"), "persona.weaver");
  CHECK(world["state"]["word"] == "Updated since you wrote this");
  CHECK(world["draft_blocked"] == "Drafts wait while AI is paused for this session.");  // en-proto's kAiPausedDraft
  CHECK_FALSE(world.contains("draft_help"));
  // A newer file is shown read-only, every field locked; a refused one says so.
  CharacterFacts odd = *f;
  odd.rows[0].newer = true;
  odd.rows[1].refused = true;
  const json newer = Characters::document_body(&odd, "persona.ferryman");
  CHECK(newer["state"]["word"] == "Newer file");
  for (const json& field : newer["fields"]) CHECK(field.contains("locked"));
  const json refused = Characters::document_body(&odd, "persona.weaver");
  CHECK(refused["state"]["word"] == "Not loaded");
  CHECK_FALSE(newer.contains("saved"));  // the file is there, though nothing of it is used
  CHECK_FALSE(refused.contains("saved"));
}

TEST_CASE("characters: somebody met with no profile of ours, before and after the player writes one (S15.1.c)") {
  Space s;
  const SpaceFacts f = facts_with(test::characters_fixture("world"));
  const json list = Characters::list_body(f.characters);
  REQUIRE(list["rows"].size() == 6);
  CHECK(list["rows"][2] == json{{"id", "mine.p70100"}, {"name", "Reed Cutter"}, {"role", ""},
                                {"group", "Your own characters"}});  // the heading says whose
  CHECK(list["rows"][1] == json{{"id", "mine.p70200"}, {"name", "Tollhouse Maud"}, {"role", "Not written yet"},
                                {"group", "People you have met"}});
  // Only met: nothing to show, so no Profile tab, and never a word of theirs or ours on who they are.
  CHECK(Characters::general_body(f.characters, "mine.p70200") == json{{"items", json::array()}});
  CHECK(Characters::general_body(f.characters, "mine.p70100")["items"].size() == 3);
  const json blank = s.body("profiles/mine.p70200", f);
  CHECK(blank["state"]["word"] == "Not written yet");
  std::vector<std::string> ids;
  for (const json& field : blank["fields"]) {
    ids.push_back(field["id"]);
    if (field["id"] == "own_limit" || field["id"] == "reply_words_max")
      continue;                                               // never unset: everybody's stands there
    CHECK(field["nullable"] == (field["id"] != "identity"));  // the one field that must be there
    if (field["id"] != "identity") CHECK(field["value"].is_null());
    CHECK_FALSE(field.contains("reference"));  // nothing shipped stands beside it
  }
  std::vector<std::string> all(kOwnDocFields.begin(), kOwnDocFields.end());
  all.insert(all.end() - 1, "own_limit");
  std::erase(all, "later");  // no turn of the land is seen yet: nothing says that one may come (SP1)
  CHECK(ids == all);
  CHECK(doc_of(blank, "identity")["value"] == "");
  CHECK(doc_of(blank, "brief")["kind"] == "line");
  CHECK(doc_of(blank, "knows")["max_items"] == 6);
  CHECK(doc_of(blank, "diction")["max_words"] == 40);
  const json mine = s.body("profiles/mine.p70100", f);
  CHECK(mine["state"]["word"] == "Met elsewhere");
  CHECK(mine["rev"] == 2);
  CHECK(doc_of(mine, "knows")["value"].size() == 2);
  const json later = doc_of(mine, "later");
  CHECK(later["kind"] == "list");
  CHECK(later["max_items"] == 4);
  CHECK(later["nullable"] == true);
  CHECK(later["value"] ==
        json::array({json{{"text", "No carts come from the mill any more."}, {"choice", "mill_burned"}}}));
  CHECK(later["choices"] ==
        json::array({json{{"value", "mill_burned"}, {"label", "The burning of the old mill"}},
                     json{{"value", "bridge_lost"}, {"label", "The loss of the stone bridge"}}}));
  CHECK(doc_of(mine, "pronouns")["value"] == "she");
  CharacterFacts odd = *f.characters;
  odd.rows[2].again = false;
  CHECK(Characters::document_body(&odd, "mine.p70100")["state"]["word"] == "Saved");
  odd.rows[2].layer = false;
  odd.rows[2].refused = true;
  CHECK(Characters::document_body(&odd, "mine.p70100")["state"]["line"] ==
        "Your file holds a problem, so they have no profile for now. Check shows what to fix.");
  CHECK_FALSE(Characters::list_body(&odd)["rows"][2].contains("tag"));
  // One of theirs met on this journey stands among the people met, and says there whose it is.
  JourneyFacts journey;
  MemberFacts met;
  met.persona = "p70100";
  met.name = "Reed Cutter";
  met.met = 1;
  journey.members.push_back(met);
  MemoryFacts lived;
  lived.loaded = true;
  lived.journeys.push_back(journey);
  const json among = Characters::list_body(f.characters, &lived)["rows"];
  const auto cutter = std::find_if(among.begin(), among.end(), [](const json& r) { return r["id"] == "mine.p70100"; });
  REQUIRE(cutter != among.end());
  CHECK((*cutter)["group"] == "People you have met");
  CHECK((*cutter)["tag"] == "Yours");
  CHECK((*cutter)["role"] == "A character of your own");
  CHECK(Characters::list_body(&odd)["rows"][2]["id"] == "mine.p70100");  // refused, and still theirs
  // The commands take all of its fields, each of its kind, and nothing else; a reset before a save has nothing to do.
  const auto error_of = [&](std::string_view name, json args) {
    const std::string r = s.command(cmd(name, args), f, 77);
    return r.empty() ? std::string("deferred") : json::parse(r).value("error", std::string("ok"));
  };
  const auto save = [&](std::string_view key, const json& doc) {
    return error_of("profile.save", {{"target", key}, {"rev", 0}, {"doc", doc}});
  };
  json doc = json::object();
  for (const std::string_view id : kOwnDocFields) doc[std::string(id)] = nullptr;
  doc["identity"] = "You mend nets.";
  doc["knows"] = json::array({"The toll is a coin.", {{"text", "The bridge is old."}, {"key", "2"}}});
  doc["later"] = json::array({{{"text", "The mill is ash."}, {"choice", "mill_burned"}, {"key", "1"}}});
  CHECK(save("mine.p70200", doc) == "deferred");
  CHECK(save("mine.p70200", {{"knows", "one"}}) == "invalid_value");
  CHECK(save("mine.p70200", {{"later", json::array({"one"})}}) == "invalid_value");  // no turn is named
  CHECK(save("mine.p70200", {{"later", json::array({{{"text", "one"}}})}}) == "invalid_value");
  CHECK(save("mine.p70200", {{"identity", json::array({"one"})}}) == "invalid_value");
  CHECK(save("mine.p70200", {{"stages", "one"}}) == "invalid_value");
  CHECK(save("persona.weaver", {{"identity", "You weave."}}) == "invalid_value");  // never over one of ours
  CHECK(error_of("profile.reset", {{"target", "mine.p70200"}, {"all", true}, {"confirm", true}}) == "ok");
  CHECK(error_of("profile.reset", {{"target", "mine.p70100"}, {"all", true}, {"confirm", true}}) == "deferred");
  const std::vector<ProfileRequest> rs = s.take_profile_requests();
  REQUIRE(rs.size() == 2);
  CHECK(rs[0].key == "mine.p70200");
  CHECK(rs[0].doc["knows"] == json::array({"The toll is a coin.", "The bridge is old."}));
  CHECK(rs[0].doc["later"] == json::array({json{{"text", "The mill is ash."}, {"choice", "mill_burned"}}}));
}

TEST_CASE("characters: the Tarnished's own bio: the list's first row, its two fields and its commands (O46)") {
  Space s;
  const SpaceFacts f = facts_with(test::characters_fixture("world"));
  CHECK(Characters::list_body(f.characters)["rows"][0] ==
        json{{"id", "tarnished"}, {"name", "You, the Tarnished"}, {"role", "What any stranger sees of you"},
             {"group", "You"}});
  CHECK(Characters::general_body(f.characters, "tarnished")["items"] ==
        json::array({json{{"label", "Who you appear to be"},
                          {"value", "A wanderer who talks little and pays in full."}}}));
  const json doc = s.body("profiles/tarnished", f);
  CHECK(doc["state"]["word"] == "Saved");
  CHECK(doc["state"]["line"] == "Everyone you talk with sees you so from their next line.");
  std::vector<std::string> ids;
  for (const json& field : doc["fields"]) {
    ids.push_back(field["id"]);
    CHECK(field["nullable"] == true);
    CHECK_FALSE(field.contains("reference"));
  }
  CHECK(ids == std::vector<std::string>(kTarnishedDocFields.begin(), kTarnishedDocFields.end()));
  CHECK(doc_of(doc, "summary")["max_words"] == 60);
  CHECK(doc_of(doc, "appearance")["max_words"] == 40);
  CHECK(doc_of(doc, "appearance")["value"].is_null());
  CharacterFacts odd = *f.characters;
  odd.rows[0].layer = false;
  CHECK(Characters::document_body(&odd, "tarnished")["state"]["word"] == "Not written yet");
  odd.rows[0].refused = true;
  CHECK(Characters::document_body(&odd, "tarnished")["state"]["line"] ==
        "Your file holds a problem, so nobody reads it for now. Check shows what to fix.");
  const auto save = [&](const json& d) {
    const std::string r =
        s.command(cmd("profile.save", {{"target", "tarnished"}, {"rev", 1}, {"doc", d}}), f, 78);
    return r.empty() ? std::string("deferred") : json::parse(r).value("error", std::string("ok"));
  };
  CHECK(save({{"summary", nullptr}, {"appearance", "Tall."}}) == "deferred");
  CHECK(save({{"identity", "You are tall."}}) == "invalid_value");  // a character's own field, never theirs
  CHECK(save({{"instructions", "Speaks low."}}) == "invalid_value");
}

TEST_CASE("characters: a kind's notes: its own document on NPC types, and why any other row takes none") {
  Space s;
  SpaceFacts f = facts_with(test::characters_fixture("world"));
  f.types = test::types_fixture("world");
  const json doc = s.body("types.notes/card.river_warden", f);
  CHECK(doc["target"] == "card.river_warden");
  CHECK(doc["rev"] == 2);
  CHECK(doc["state"]["line"] == "Your notes shape the lines a model prepares for them from now on.");
  std::vector<std::string> ids;
  for (const json& field : doc["fields"]) ids.push_back(field["id"]);
  CHECK(ids == std::vector<std::string>{"instructions", "subjects", "register", "bark_words_max"});
  CHECK(doc_of(doc, "subjects")["reference"].size() == 2);
  CHECK(doc_of(doc, "subjects")["value"].is_null());
  const json words = doc_of(doc, "bark_words_max");
  CHECK(words["value"] == 7);
  CHECK(words["reference"] == "10");
  CHECK(words["min"] == 6);
  CHECK(words["max"] == 12);
  // A kind's card is no named NPC: it stands in neither of that page's lists.
  CHECK(Characters::list_body(f.characters)["rows"].size() == 6);
  CHECK(Characters::notes_body(f.characters, "persona.ferryman").empty());
  // Every other row: no field, and why.
  for (const auto& [key, why] : std::vector<std::pair<std::string, std::string>>{
           {"unknown", "EldenNet cannot tell who this is, so there is nothing to write."},
           {"persona.ferryman", "Their notes are on Named NPCs."},
           {"kind.humanoid", "Notes are written for one type at a time: choose one of the types below."},
           {"summon.spirit", "Nothing gives them lines in this version, so notes would change nothing."}}) {
    CAPTURE(key);
    const json none = s.body("types.notes/" + key, f);
    CHECK(none["fields"].empty());
    CHECK(none["state"]["line"] == why);
  }
  CHECK(s.body("types.notes/card.nobody", f).empty());
  // Its commands take its own fields alone, and a persona's never its longest line.
  const auto error_of = [&](std::string_view key, const json& doc_in) {
    const std::string r =
        s.command(cmd("profile.save", {{"target", key}, {"rev", 2}, {"doc", doc_in}}), f, 77);
    return r.empty() ? std::string("deferred") : json::parse(r).value("error", std::string("ok"));
  };
  CHECK(error_of("card.river_warden", {{"instructions", "Speaks low."}, {"subjects", json::array({"the river"})},
                                       {"register", nullptr}, {"bark_words_max", 8}}) == "deferred");
  CHECK(error_of("card.river_warden", {{"reply_words_max", 20}}) == "invalid_value");
  CHECK(error_of("card.river_warden", {{"own_limit", true}}) == "invalid_value");
  CHECK(error_of("persona.weaver", {{"bark_words_max", 8}}) == "invalid_value");
  const std::vector<ProfileRequest> rs = s.take_profile_requests();
  REQUIRE(rs.size() == 1);
  CHECK(rs[0].key == "card.river_warden");
  CHECK(rs[0].doc["bark_words_max"] == 8);
  CHECK(rs[0].doc["subjects"] == json::array({"the river"}));
}

TEST_CASE("characters: the spoiler golden: nothing but the projected fields reaches a view (PAGES §3, SP1)") {
  // A row whose layer's fields hold a key the editor never shows, as a refused file's might: it reaches no body.
  CharacterFacts f = *test::characters_fixture("title");
  f.rows[1].fields["private_secret"] = "the hidden canary text";
  f.rows[1].fields["stages"] = json::array({"another canary"});
  std::vector<std::string> seen;
  strings_of(Characters::list_body(&f), seen);
  for (const ProfileRow& r : f.rows) {
    strings_of(Characters::general_body(&f, r.key), seen);
    strings_of(Characters::document_body(&f, r.key), seen);
  }
  CHECK(std::none_of(seen.begin(), seen.end(), [](const std::string& s) { return s.find("canary") != std::string::npos; }));
  // Each document holds exactly the four fields a layer may set; each general profile its five labels at most.
  const json doc = Characters::document_body(&f, "persona.weaver");
  std::vector<std::string> ids;
  for (const json& field : doc["fields"]) ids.push_back(field["id"]);
  CHECK(ids == std::vector<std::string>{"instructions", "subjects", "register", "own_limit", "reply_words_max"});
}

TEST_CASE("characters: the commands, checked at the one entry point, then handed to the DLL") {
  Space s;
  const SpaceFacts f = facts_with(test::characters_fixture("title"));
  const json good_doc = {{"instructions", "Hums."}, {"subjects", json::array({"the river", json{{"text", "boats"}, {"key", "k1"}}})},
                         {"register", nullptr}, {"reply_words_max", 20}};
  SUBCASE("the switch of a limit of their own: off, no number is kept; on, the one beside it") {
    const auto saved = [&](const json& doc) -> json {
      if (!s.command(cmd("profile.save", {{"target", "persona.ferryman"}, {"rev", 0}, {"doc", doc}}), f, 77).empty())
        return "refused";
      std::vector<ProfileRequest> rs = s.take_profile_requests();
      REQUIRE(rs.size() == 1);
      return rs[0].doc;
    };
    CHECK(saved({{"own_limit", false}, {"reply_words_max", 20}}) == json{{"reply_words_max", nullptr}});
    CHECK(saved({{"reply_words_max", 20}, {"own_limit", false}}) == json{{"reply_words_max", nullptr}});
    CHECK(saved({{"own_limit", true}, {"reply_words_max", 20}}) == json{{"reply_words_max", 20}});
    CHECK(saved({{"own_limit", "on"}, {"reply_words_max", 20}}) == "refused");
  }
  SUBCASE("refused at once, each by its code") {
    const auto error_of = [&](std::string_view name, const json& args) {
      const std::string r = s.command(cmd(name, args), f, 77);
      return r.empty() ? std::string("deferred") : json::parse(r).value("error", std::string("ok"));
    };
    CHECK(error_of("profile.save", {{"target", "persona.nobody"}, {"rev", 0}, {"doc", good_doc}}) == "invalid_value");
    CHECK(error_of("profile.save", {{"target", "persona.ferryman"}, {"rev", -1}, {"doc", good_doc}}) == "invalid_value");
    CHECK(error_of("profile.save", {{"target", "persona.ferryman"}, {"rev", 0}, {"doc", {{"identity", "x"}}}}) ==
          "invalid_value");
    CHECK(error_of("profile.check", {{"target", "persona.ferryman"}, {"rev", 0}, {"doc", {{"instructions", 4}}}}) ==
          "invalid_value");
    CHECK(error_of("profile.check", {{"target", "persona.ferryman"}, {"rev", 0}, {"doc", {{"subjects", {1, 2}}}}}) ==
          "invalid_value");
    CHECK(error_of("profile.reset", {{"target", "persona.weaver"}, {"all", true}}) == "confirm_required");
    CHECK(error_of("profile.reset", {{"target", "persona.ferryman"}, {"all", true}, {"confirm", true}}) == "ok");
    CHECK(error_of("profile.reset", {{"target", "persona.ferryman"}, {"all", true}}) == "confirm_required");
    CHECK(error_of("profile.draft", {{"target", "persona.ferryman"}, {"notes", std::string(401, 'n')}}) ==
          "invalid_value");
    CHECK(error_of("profile.draft", {{"target", "persona.ferryman"}, {"notes", "   "}}) == "invalid_value");
    CHECK(error_of("profile.draft", {{"target", "persona.ferryman"}}) == "invalid_value");
    CHECK(s.take_profile_requests().empty());
    // Without a reply handle (the two-argument form) nothing can be answered later: refused as internal.
    CHECK(json::parse(s.command(cmd("profile.restore", {{"target", "persona.ferryman"}}), f))["error"] == "internal");
    // A draft while the helper may not run: refused in the page's own words.
    const SpaceFacts blocked = facts_with(test::characters_fixture("world"));
    const json r = json::parse(s.command(cmd("profile.draft", {{"target", "persona.ferryman"}, {"notes", "a ferryman"}}),
                                         blocked, 5));
    CHECK(r["error"] == "not_now");
    CHECK(r["detail"] == "Drafts wait while AI is paused for this session.");
  }
  SUBCASE("taken: no answer now, a request for the DLL with its reply handle") {
    CHECK(s.command(cmd("profile.save", {{"target", "persona.ferryman"}, {"rev", 0}, {"doc", good_doc}}, 11), f, 501)
              .empty());
    CHECK(s.command(cmd("profile.draft", {{"target", "persona.weaver"}, {"notes", "nets and knots"}}, 12), f, 502).empty());
    CHECK(s.command(cmd("profile.reset", {{"target", "persona.weaver"}, {"all", true}, {"confirm", true}}, 13), f, 503)
              .empty());
    const std::vector<ProfileRequest> rs = s.take_profile_requests();
    REQUIRE(rs.size() == 3);
    CHECK(rs[0].kind == ProfileRequest::Kind::Save);
    CHECK(rs[0].reply == 501);
    CHECK(rs[0].id == 11);
    CHECK(rs[0].key == "persona.ferryman");
    CHECK(rs[0].doc["subjects"] == json{"the river", "boats"});  // an item's text; its key is the view's
    CHECK(rs[0].doc["register"].is_null());
    CHECK(rs[1].kind == ProfileRequest::Kind::Draft);
    CHECK(rs[1].notes == "nets and knots");
    CHECK(rs[2].kind == ProfileRequest::Kind::Reset);
    const std::vector<SpaceNote> notes = s.take_notes();
    REQUIRE(notes.size() == 3);
    CHECK(notes[0].topic == "profile.save");
    CHECK(notes[0].key == "persona.ferryman");
    CHECK(notes[0].result == "taken");
  }
}

TEST_CASE("characters: answers come later with their reply handles: messages, a conflict, the chosen row, a draft") {
  Space s;
  const SpaceFacts f = facts_with(test::characters_fixture("title"));
  REQUIRE(s.command(cmd("profile.save", {{"target", "persona.ferryman"}, {"rev", 0}, {"doc", json::object()}}, 21), f, 601)
              .empty());
  REQUIRE(s.command(cmd("profile.check", {{"target", "persona.ferryman"}, {"rev", 0}, {"doc", json::object()}}, 22), f, 602)
              .empty());
  REQUIRE(s.command(cmd("profile.draft", {{"target", "persona.ferryman"}, {"notes", "a ferryman"}}, 23), f, 603).empty());
  const std::vector<ProfileRequest> rs = s.take_profile_requests();
  REQUIRE(rs.size() == 3);
  ProfileAnswer saved;
  saved.chosen = "persona.ferryman";
  s.answer_profile(rs[0], saved);
  ProfileAnswer checked;
  checked.messages = {ProfileMessage{"subjects", 1, false, "Write a subject as a short phrase."},
                      ProfileMessage{"", -1, true, "This file could not be read."}};
  s.answer_profile(rs[1], checked);
  ProfileAnswer drafted;
  drafted.draft = {{"instructions", "Poles slowly."}};
  drafted.notice = "A sentence was left out.";
  s.answer_profile(rs[2], drafted);
  const auto answers = s.take_answers();
  REQUIRE(answers.size() == 3);
  CHECK(answers[0].first == 601);
  const json a0 = json::parse(answers[0].second);
  CHECK(a0 == json{{"v", 1}, {"t", "result"}, {"space", "eldennet"}, {"id", 21}, {"ok", true},
                   {"body", {{"chosen", "persona.ferryman"}}}});
  const json a1 = json::parse(answers[1].second);
  CHECK(a1["body"]["messages"][0] == json{{"field", "subjects"}, {"item", 1}, {"level", "warning"},
                                          {"words", "Write a subject as a short phrase."}});
  CHECK_FALSE(a1["body"]["messages"][1].contains("field"));  // about the whole file
  CHECK(a1["body"]["messages"][1]["level"] == "error");
  const json a2 = json::parse(answers[2].second);
  CHECK(a2["body"]["draft"]["instructions"] == "Poles slowly.");
  CHECK(a2["body"]["notice"] == "A sentence was left out.");
  CHECK(s.take_answers().empty());
  // A conflict and a refused save: the code, the words, the messages; never a chosen row on an error.
  REQUIRE(s.command(cmd("profile.save", {{"target", "persona.weaver"}, {"rev", 2}, {"doc", json::object()}}, 24), f, 604)
              .empty());
  const ProfileRequest late = s.take_profile_requests().at(0);
  ProfileAnswer conflict;
  conflict.error = "conflict";
  conflict.detail = "Changed elsewhere since you opened it.";
  conflict.chosen = "persona.weaver";
  s.answer_profile(late, conflict);
  const json c = json::parse(s.take_answers().at(0).second);
  CHECK(c["error"] == "conflict");
  CHECK(c["detail"] == "Changed elsewhere since you opened it.");
  CHECK_FALSE(c.contains("body"));
}

TEST_CASE("characters: the list and each member watched are published on change, nothing unwatched") {
  Space s;
  const CharacterFacts* title = test::characters_fixture("title");
  SpaceFacts f = facts_with(title);
  std::vector<std::string> frames;
  s.collect(f, 0, frames);
  CHECK(frames.empty());
  s.watched(sub(kNamedList));
  s.watched(sub("profiles/persona.weaver"));
  s.watched(sub("named/persona.nobody"));  // no such row: said once to have nothing (its tab goes, GraceUI's D432)
  s.watched(sub("types/card.nobody"));     // a kind has no tabs: nothing published
  s.collect(f, 10, frames);
  REQUIRE(frames.size() == 3);
  std::vector<std::string> topics;
  for (const std::string& t : frames) topics.push_back(json::parse(t)["topic"]);
  std::sort(topics.begin(), topics.end());
  CHECK(topics == std::vector<std::string>{"named.list", "named/persona.nobody", "profiles/persona.weaver"});
  frames.clear();
  s.collect(f, 20, frames);
  CHECK(frames.empty());  // nothing changed
  // A save moves the weaver's layer on: only its member is published again.
  CharacterFacts next = *title;
  next.revision = 9;
  next.rows[1].rev = 4;
  f.characters = &next;
  s.collect(f, 30, frames);
  REQUIRE(frames.size() == 1);
  CHECK(json::parse(frames[0])["body"]["rev"] == 4);
  frames.clear();
  s.unwatched(unsub("profiles/persona.weaver"));
  next.rows[1].rev = 5;
  s.collect(f, 40, frames);
  CHECK(frames.empty());
  // Before the content loads, the list is published empty.
  Space before;
  before.watched(sub(kNamedList));
  before.watched(sub("named/persona.weaver"));  // not known yet: nothing said of them
  frames.clear();
  before.collect(SpaceFacts{}, 0, frames);
  REQUIRE(frames.size() == 1);
  CHECK(json::parse(frames[0])["body"]["rows"].empty());
}
