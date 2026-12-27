// The memory pages (memory.hpp; PAGES §4.6.1, §4.6.4, §4.6.5; SP1 to SP9): the Journey's choices, each page's bodies by
// journey, the keys, what is never shown, the transcripts asked for, and the forgets through the one command path.
// All data is invented (memory_fixture.hpp).
#include <doctest.h>

#include <algorithm>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include "en/overlay/memory.hpp"
#include "en/overlay/space.hpp"
#include "memory_fixture.hpp"

using namespace en::overlay;
using nlohmann::json;
namespace proto = en::proto;

namespace {

const MemoryFacts* world() { return test::memory_fixture("world"); }

// How somebody of a journey is, by their id.
json how(const MemoryFacts& f, std::uint16_t journey, std::string_view persona) {
  const JourneyFacts* j = f.journey(journey);
  if (j == nullptr) return json::object();
  for (const MemberFacts& m : j->members) {
    if (m.persona == persona) return how_they_are(f, *j, m);
  }
  return json::object();
}

}  // namespace

TEST_CASE("memory pages: the Journey lists every journey, the earlier read only, the current one first in view") {
  const json j = MemoryPages::body(kJourneysTopic, world());
  REQUIRE(j["choices"].size() == 2);
  CHECK(j["choices"][0] == json{{"id", "1"}, {"label", "Journey 1"}, {"read_only", true}});
  CHECK(j["choices"][1] == json{{"id", "2"}, {"label", "Journey 2"}});
  CHECK(j["current"] == "2");
  // Before a playthrough: no choice, and so no chooser (GraceUI D254).
  CHECK(MemoryPages::body(kJourneysTopic, nullptr) == json{{"choices", json::array()}});
}

TEST_CASE("memory pages: how somebody met is, in words, on the journey in view") {
  CHECK(how(*world(), 2, "lantern_keeper")["sentence"].get<std::string>().rfind("Here now. Met once, after 12 min", 0) == 0);
  // Their state as last perceived (never from a flag: SP7), the meetings, how they stand to you, what they saw of you.
  const json met = how(*world(), 1, "lantern_keeper");
  CHECK(met["sentence"] == "Alive when last met. Met 4 times, first after 10 min of play and last after 2 h 30. "
                           "Warm towards you. They have seen you pass by twice.");
  CHECK_FALSE(met.contains("items"));
  // Met once: one time, said once; no journal, so nothing of how they stand to you.
  CHECK(how(*world(), 1, "ferry_warden")["sentence"].get<std::string>().find("Met once, after 50 min of play.") !=
        std::string::npos);
  // Seen, never met: nothing of them (SP4, SP5).
  MemoryFacts unmet = *world();
  for (JourneyFacts& j : unmet.journeys) {
    for (MemberFacts& m : j.members) m.met = 0;
  }
  CHECK(how(unmet, 1, "lantern_keeper").empty());
  // All of it within a minute: one time again; and the first minute of a journey has words, not "0 min".
  MemoryFacts close = *world();
  for (JourneyFacts& j : close.journeys) {
    for (MemberFacts& m : j.members) {
      if (m.persona != "lantern_keeper") continue;
      m.first_met_pt = 600000;
      m.last_met_pt = 601000;
    }
  }
  CHECK(how(close, 1, "lantern_keeper")["sentence"].get<std::string>().find("Met 4 times, after 10 min of play. ") !=
        std::string::npos);
  for (JourneyFacts& j : close.journeys) {
    for (MemberFacts& m : j.members) m.first_met_pt = 59999;
  }
  CHECK(how(close, 1, "lantern_keeper")["sentence"].get<std::string>().find(
            "Met 4 times, first after less than a minute of play and last after 10 min. ") != std::string::npos);
}

TEST_CASE("memory pages: how each stands to you, a line for every step") {
  CHECK(disposition_line(-2) == "Hostile to you.");
  CHECK(disposition_line(-1) == "Wary of you.");
  CHECK_FALSE(disposition_line(0).empty());
  CHECK(disposition_line(1) == "Warm towards you.");
  CHECK(disposition_line(2) == "Fond of you.");
}

TEST_CASE("memory pages: the status word's precedence: Here now, then Fell, then Away, then Alive when last met") {
  MemoryFacts f;
  f.loaded = true;
  f.current = 1;
  JourneyFacts j;
  j.journey = 1;
  j.current = true;
  // Each invented member: (here, fell, away) and the word it must read.
  const struct {
    const char* id;
    bool here, fell, away;
    const char* word;
  } cases[] = {{"a1", true, true, true, "Here now"},  {"a2", false, true, true, "Fell"},
               {"a3", false, false, true, "Away"},     {"a4", false, false, false, "Alive when last met"},
               {"a5", true, false, true, "Here now"},  {"a6", false, true, false, "Fell"}};
  for (const auto& c : cases) {
    MemberFacts m;
    m.persona = c.id;
    m.name = std::string("Member ") + c.id;
    m.met = 1;
    m.first_met_pt = 60000;
    m.last_met_pt = 60000;
    m.here = c.here;
    m.fell = c.fell;
    m.away = c.away;
    j.members.push_back(m);
  }
  f.journeys = {j};
  for (const auto& c : cases) {
    CAPTURE(c.id);
    CHECK(how(f, 1, c.id)["sentence"].get<std::string>().rfind(std::string(c.word) + ".", 0) == 0);
  }
}

TEST_CASE("memory pages: Events tells a journey's perceived events in Home's words, with who else met knows") {
  const json b = MemoryPages::body("events/1", world());
  REQUIRE(b["rows"].size() == 6);  // the unmet stranger's death is not told (SP5)
  const auto row = [&](const char* id) {
    for (const json& x : b["rows"]) {
      if (x["id"] == id) return x;
    }
    return json{};
  };
  CHECK(b["rows"][0]["id"] == "105");
  CHECK(row("103") == json{{"id", "103"}, {"when", "1 h 08"}, {"who", "You"}, {"what", "Won a great fight"},
                           {"sort", "Fights and deaths"},
                           {"knew", "Merrit of the Ferry"}});  // the unmet stranger neither named nor counted
  CHECK(row("102")["who"] == "Merrit of the Ferry");
  // Likely is marked after its kind (GR89's points 17 and 18), and only what is not certain is.
  CHECK(row("102")["sure"] == "Likely");
  CHECK(b["columns"][0]["id"] == "when");
  CHECK(b["columns"][3] == json{{"id", "sort"}, {"label", "Kind"}, {"tag", "sure"}});
  MemoryFacts sure = *world();
  for (PastEvent& e : sure.journeys[1].past) e.conf = 1.0f;
  const json certain = MemoryPages::body("events/2", &sure);
  CHECK_FALSE(certain["columns"][3].contains("tag"));  // nothing in doubt, and nothing said of it
  for (const json& r : certain["rows"]) CHECK_FALSE(r.contains("sure"));
  CHECK_FALSE(row("102").contains("knew"));  // the one it is about, not "else"
  CHECK(row("105")["sort"] == "People");
  CHECK(row("100")["knew"] == "Merrit of the Ferry, Oswin the Lamplighter");
  CHECK(row("99")["sort"] == "Journey");
  MemoryFacts unread = *world();
  unread.journeys[1].past_read = false;
  CHECK(MemoryPages::body("events/2", world())["rows"].size() == 4);
  CHECK(MemoryPages::body("events/2", &unread).empty());  // not read yet: absence is silent
  CHECK(MemoryPages::body("events/9", world()).empty());
  CHECK(MemoryPages::body("events/x", world()).empty());
  CHECK(MemoryPages::body("events/1", nullptr).empty());
  // More people than the row names: the rest by their number.
  MemoryFacts f = *world();
  JourneyFacts& j = f.journeys[0];
  for (const char* id : {"a_first", "b_second", "c_third"}) {
    MemberFacts m;
    m.persona = id;
    m.name = id;
    m.met = 1;
    j.members.push_back(m);
  }
  for (PastEvent& e : j.past) {
    if (e.id == 103) e.knew = {"a_first", "b_second", "c_third", "ferry_warden", "lantern_keeper"};
  }
  const json many = MemoryPages::body("events/1", &f);
  CHECK(many["rows"][1]["knew"] == "Merrit of the Ferry, Oswin the Lamplighter, a_first and 2 more");
  // Watched: asked of the DLL once while the file stays open.
  MemoryPages pages;
  pages.want({"events/1", "events/9", "events/x"}, world());
  pages.want({"events/1"}, world());
  CHECK(pages.take_requests() ==
        std::vector<MemoryRequest>{MemoryRequest{MemoryRequest::Kind::Seen, 1, {}, 0}});
  pages.want({}, nullptr);
  pages.want({"events/1"}, world());
  CHECK(pages.take_requests().size() == 1);
}

TEST_CASE("memory pages: a stored event as History › Events tells it, from its row alone") {
  proto::StoredEvent e;
  e.id = 9;
  e.journey = 2;
  e.t_play_ms = 1000;
  e.conf = 0.95f;
  e.seen = true;
  e.payload = "{}";
  e.audience = {{"wren", proto::How::Witnessed}, {"kale", proto::How::Direct}};
  const auto kind = [&](const char* k, const char* subject, const char* payload) -> std::optional<proto::SeenKind> {
    e.kind = k;
    e.subject = subject;
    e.payload = payload;
    const auto p = past_of(e);
    return p ? std::optional(p->event.kind) : std::nullopt;
  };
  using Kind = proto::SeenKind;
  CHECK(kind("GraceRested", "player", "{}") == Kind::GraceRested);
  CHECK(kind("GraceLit", "player", "{}") == Kind::GraceLit);
  CHECK(kind("BossFightStarted", "", R"({"bars":[1]})") == Kind::GreatFightBegan);
  CHECK(kind("BossFightEnded", "", R"({"bars":[1],"outcome":"Victory"})") == Kind::GreatFightWon);
  CHECK(kind("BossFightEnded", "", R"({"bars":[1],"outcome":"Left"})") == Kind::GreatFightLeft);
  CHECK(kind("BossFightEnded", "", R"({"bars":[1],"outcome":"Unknown"})") == Kind::GreatFightOver);
  CHECK_FALSE(kind("BossFightEnded", "", R"({"bars":[1],"outcome":"Death"})"));  // the Tarnished's death says it
  CHECK(kind("PlayerDied", "player", "{}") == Kind::PlayerDied);
  CHECK(kind("PersonaSeen", "persona:kale", "{}") == Kind::PersonaSeen);
  CHECK(kind("PersonaAttacked", "persona:kale", "{}") == Kind::PersonaAttacked);
  CHECK(kind("FoughtBeside", "persona:kale", "{}") == Kind::FoughtBeside);
  CHECK(kind("NativeTalkEnded", "persona:kale", "{}") == Kind::NativeTalk);
  CHECK_FALSE(kind("NativeTalkEnded", "npc:4711", "{}"));  // nobody with a profile
  CHECK_FALSE(kind("StageChanged", "persona:kale", "{}"));
  CHECK_FALSE(kind("FlagChanged", "", "{}"));
  CHECK_FALSE(kind("NpcSaid", "persona:kale", "{}"));  // talk is on Conversations
  CHECK(kind("PersonaDied", "persona:kale", "not json") == Kind::PersonaDied);
  CHECK_FALSE(past_of(e)->event.by_tarnished);
  e.payload = R"({"by_player":true})";
  const auto p = past_of(e);
  REQUIRE(p);
  CHECK(p->event.by_tarnished);
  CHECK(p->event.who == proto::SeenActor{proto::SeenActor::Kind::Persona, "kale", {}});
  CHECK(p->event.journey == 2);
  CHECK(p->event.t_play_ms == 1000);
  CHECK(p->id == 9);
  CHECK(p->knew == std::vector<std::string>{"kale", "wren"});  // sorted
  e.seen = false;
  CHECK_FALSE(past_of(e));  // SP7
}

TEST_CASE("memory pages: Conversations by journey, keys as strings of digits, and the transcript as it was shown") {
  const json list = MemoryPages::body("conversations/2", world());
  REQUIRE(list["rows"].size() == 2);
  CHECK(list["rows"][0]["id"] == "12");
  CHECK(list["rows"][0]["ended"] == "Still open");
  // Under the person's name, by the play time it began at, with how much was said.
  CHECK(list["rows"][0]["with"] == "Oswin the Lamplighter");
  CHECK(list["rows"][0]["when"].get<std::string>().find(' ') != std::string::npos);
  CHECK(list["rows"][0]["lines"].get<std::string>().ends_with(" lines"));
  CHECK(list["columns"][0]["id"] == "when");
  const json first = MemoryPages::body("conversations/1", world());
  CHECK(first["rows"][0]["ended"] == "You travelled");
  // What else they may be looked for by is for the search alone (O278): there only where there is something, never drawn.
  CHECK(first["rows"][0]["also"] == json::array({"lantern keeper"}));
  CHECK_FALSE(list["rows"][0].contains("also"));
  for (const json& c : first["columns"]) CHECK(c["id"] != "also");
  // Twenty talks among five people, newest first as the store gives them: every row names its person, by whom the page
  // groups the list, and says when and how much, so that no two talks with one person read alike.
  MemoryFacts many = *world();
  std::vector<ConversationFacts> talks;
  for (int i = 0; i < 20; ++i) {
    ConversationFacts c;
    c.id = 100u + static_cast<unsigned>(i);
    c.persona = "person_" + std::to_string(i % 5);
    c.name = "Person " + std::to_string(i % 5);
    c.started_pt = static_cast<std::uint64_t>(20 - i) * 600'000;
    c.ended_pt = c.started_pt + 60'000;
    c.end_reason = "travel";
    c.lines = static_cast<std::uint32_t>(2 + i);
    talks.push_back(std::move(c));
  }
  for (JourneyFacts& j : many.journeys) {
    if (j.journey == 2) j.conversations = talks;
  }
  const json twenty = MemoryPages::body("conversations/2", &many)["rows"];
  REQUIRE(twenty.size() == 20);
  std::map<std::string, std::set<std::string>> said;
  for (const json& r : twenty) said[r["with"]].insert(r["when"].get<std::string>() + ", " + r["lines"].get<std::string>());
  CHECK(said.size() == 5);
  for (const auto& [who, rows] : said) CHECK(rows.size() == 4);
  CHECK(twenty[0]["with"] == "Person 0");  // whom you last spoke with stands first
  const json t = MemoryPages::body("conversation/12", world());
  REQUIRE(t["lines"].size() == 2);  // still open: no word of an end
  CHECK(t["lines"][0]["who"] == "You");
  CHECK(t["lines"][0]["own"] == true);
  CHECK(t["lines"][1]["who"] == "Oswin the Lamplighter");
  CHECK(t["lines"][1]["text"] == "It keeps me as I keep it.");
  CHECK_FALSE(t["lines"][1].contains("own"));
  // Once it is over, how it ended comes last, a line of nobody's.
  MemoryFacts over = *world();
  for (JourneyFacts& j : over.journeys) {
    for (ConversationFacts& c : j.conversations) {
      if (c.id != 12) continue;
      c.end_reason = "travel";
      c.ended_pt = 3'600'000;
    }
  }
  const json ended = MemoryPages::body("conversation/12", &over)["lines"];
  REQUIRE(ended.size() == 3);
  CHECK(ended[2] == json{{"text", "You travelled."}, {"when", "1 h 00"}});
  CHECK(MemoryPages::body("conversation/7", world()).empty());  // not read yet: absence is silent
  CHECK(MemoryPages::body("conversation/x7", world()).empty());
  // Forgotten since it was read: its words are gone with it, whoever still asks by its number (MEM §9.5).
  MemoryFacts gone = *world();
  for (JourneyFacts& j : gone.journeys)
    std::erase_if(j.conversations, [](const ConversationFacts& c) { return c.id == 12; });
  REQUIRE(gone.transcripts.count(12) == 1);
  CHECK(MemoryPages::body("conversation/12", &gone).empty());
  // A watched transcript the facts lack is asked of the DLL once.
  MemoryPages pages;
  pages.want({"conversation/7", "conversation/12", "conversations/1"}, world());
  pages.want({"conversation/7"}, world());
  const auto asked = pages.take_requests();
  REQUIRE(asked.size() == 1);
  CHECK(asked[0].kind == MemoryRequest::Kind::Transcript);
  CHECK(asked[0].conv == 7);
}

TEST_CASE("memory pages: Memories' card, keepsakes and work, from MEM 2.2's rendered facts alone") {
  const json list = MemoryPages::body("memories/1", world());
  REQUIRE(list["rows"].size() == 2);
  CHECK(list["rows"][0]["memories"] == "Nothing yet");
  CHECK(list["rows"][1]["memories"] == "6 memories");
  const json j = MemoryPages::body("journal/1.lantern_keeper", world());
  const json& rows = j["memories"]["rows"];
  CHECK(rows[0]["text"] == "A traveller who asks after the lamp, and listens to the answer.");  // in their own words
  CHECK(j["card"].dump().find("Their journal") == std::string::npos);
  CHECK(j["card"].dump().find("Memory work") == std::string::npos);  // nothing is being written
  CHECK(MemoryPages::body("memory.one/1.lantern_keeper.k1", world()).dump().find(
            "How much it matters to them: most of all, the one they hold on to before any other.") != std::string::npos);
  CHECK(MemoryPages::body("journal/1.ferry_warden", world())["memories"]["rows"].empty());
  // How they came by it, in words: from the Tarnished, or from others (MEM §2.5).
  const auto basis = [](Learned how) {
    MemoryFacts f = *world();
    for (JourneyFacts& g : f.journeys) {
      for (MemberFacts& m : g.members) {
        for (KeepsakeFacts& k : m.keepsakes) k.how = how;
      }
    }
    const std::string all = MemoryPages::body("memory.one/1.lantern_keeper.k1", &f).dump();
    const std::size_t at = all.find("How they know it: ") + 18;
    return all.substr(at, all.find('.', at) - at);
  };
  CHECK(basis(Learned::Seen) == "seen");
  CHECK(basis(Learned::Told) == "you told them");
  CHECK(basis(Learned::Heard) == "heard from others");
  // The name they hold of yours: told, or only overheard.
  const auto name_label = [&](bool heard) {
    MemoryFacts f = *world();
    for (JourneyFacts& g : f.journeys) {
      for (MemberFacts& m : g.members) {
        m.told_name = "Wren";
        m.told_name_heard = heard;
      }
    }
    const std::string all = MemoryPages::body("journal/1.lantern_keeper", &f).dump();
    return all.find(heard ? "The name they overheard" : "The name you told them") != std::string::npos;
  };
  CHECK(name_label(false));
  CHECK(name_label(true));
  CHECK(j["forget"]["rows"].empty());  // an earlier journey is read only: no button that would only say so
  CHECK(MemoryPages::body("journal/2.lantern_keeper", world())["forget"]["rows"][0]["id"] == "2.lantern_keeper");
  const std::string text = j.dump();
  for (const char* never : {"stage_seen", "world_seen", "spoke_pt", "verified:", "world_cued"}) {
    CHECK(text.find(never) == std::string::npos);
  }
  CHECK(MemoryPages::body("journal/2.lantern_keeper", world())["card"]["items"].back() ==
        json{{"label", "Memory work"}, {"value", "One more is being written."}});
  // On an earlier journey nothing is being written any more, whatever waited there when it ended (MEM §9.4).
  MemoryFacts waits = *world();
  for (JourneyFacts& g : waits.journeys) {
    for (MemberFacts& m : g.members) m.queued = 1;
  }
  CHECK(MemoryPages::body("journal/1.lantern_keeper", &waits).dump().find("being written") == std::string::npos);
  // Backups in one sentence, by count, no path.
  const json st = MemoryPages::body(kMemoryStateTopic, world());
  CHECK(st["sentence"] == "3 backups, the newest of 27 November 2026, 14:05.");
  CHECK(time_words(LocalTime{2027, 1, 3, 0, 0}) == "3 January 2027, 00:00");
  CHECK(st.dump().find(".sqlite") == std::string::npos);
  MemoryFacts none = *world();
  none.backups = 0;
  none.backup_times.clear();
  CHECK(MemoryPages::body(kMemoryStateTopic, &none)["sentence"] == "No backup yet.");
}

// The owner, 2026-12-27: "all the separate memories for the NPC should be listed and each should be able to view, edit,
// delete" (O282).
TEST_CASE("memory pages: each memory has a row of its own, opens whole, and can be worded anew or deleted alone") {
  const json now = MemoryPages::body("journal/2.lantern_keeper", world())["memories"]["rows"];
  REQUIRE(now.size() == 3);
  CHECK(now[0]["about"] == "The story so far");
  CHECK(now[1] == json{{"id", "2.lantern_keeper.k1"}, {"text", "They said they would bring oil for the lamp."},
                       {"about", "Oil, a promise"}, {"when", "10 min"}, {"stays", "Ordinary"},
                       {"subjects", {"the Tarnished", "oil", "a promise"}},
                       {"weigh", "2.lantern_keeper.k1"},
                       {"delete", "2.lantern_keeper.k1"}, {"edit", "2.lantern_keeper.k1"},
                       {"whole", "They said they would bring oil for the lamp."}});
  CHECK(now[2]["about"] == "Your last talk, word for word");
  CHECK(now[2]["text"] == "You said: \"I will bring you oil.\" And one more line.");
  CHECK(now[2]["delete"] == "2.lantern_keeper.talk");
  CHECK_FALSE(now[2].contains("edit"));  // a record of what was said: it can go, and says nothing else
  // An earlier journey's are read alone, and every kind there is has its words.
  const json then = MemoryPages::body("journal/1.lantern_keeper", world())["memories"]["rows"];
  std::vector<std::string> titles;
  for (const json& r : then) {
    titles.push_back(r["about"].get<std::string>());
    CHECK_FALSE(r.contains("edit"));
    CHECK_FALSE(r.contains("delete"));
    CHECK_FALSE(r.contains("weigh"));
    const json whole = MemoryPages::body("memory.one/" + r["id"].get<std::string>(), world());
    CHECK(whole["title"] == r["about"]);
    CHECK(whole["blocks"].size() >= 2);
  }
  // A memory of before there were subjects says whom it is about.
  CHECK(titles == std::vector<std::string>{"The story so far", "You", "What your last talk left", "How they see you",
                                          "How they see Merrit of the Ferry", "What they want now"});
  // A long one is cut at a word in its row, and whole in what opens.
  MemoryFacts f = *world();
  std::string lengthy;
  while (lengthy.size() < 600) lengthy += "K\xC3\xA9" "ep the lamp. ";
  f.journeys[1].members[0].summary = lengthy;
  const std::string row = MemoryPages::body("journal/2.lantern_keeper", &f)["memories"]["rows"][0]["text"];
  CHECK(row.size() <= 203);
  CHECK(row.ends_with("\xE2\x80\xA6"));
  CHECK(json::accept(json(row).dump()));
  CHECK(MemoryPages::body("journal/2.lantern_keeper", &f)["memories"]["rows"][0]["whole"] == lengthy);
  CHECK(MemoryPages::body("memory.one/2.lantern_keeper.summary", &f).dump().find(lengthy) != std::string::npos);
  // What is known of one: when, how long, how they know it, what of, and the talk it is from.
  const std::string all = MemoryPages::body("memory.one/2.lantern_keeper.k1", world()).dump();
  for (const char* part : {"After 10 min of play.", "How much it matters to them: ordinary.", "How they know it: you told them.",
                           "About: You.", "How it left them: hopeful.", "What it is of: plan.",
                           "From your talk after 10 min of play."}) {
    INFO(part);
    CHECK(all.find(part) != std::string::npos);
  }
  const std::string talk = MemoryPages::body("memory.one/2.lantern_keeper.talk", world()).dump();
  CHECK(talk.find("You: I will bring you oil.") != std::string::npos);
  CHECK(talk.find("Oswin the Lamplighter: Then the lamp has another winter.") != std::string::npos);
  // One that is gone says so where it was open; a key of nothing is no page at all.
  CHECK(MemoryPages::body("memory.one/2.lantern_keeper.k7", world())["title"] == "Gone");
  for (const char* no : {"memory.one/2.lantern_keeper", "memory.one/2.lantern_keeper.self", "memory.one/9.lantern_keeper.k1",
                         "memory.one/2.unmet_stranger.k1", "memory.one/k1", "memory.one/2..k1"}) {
    INFO(no);
    CHECK(MemoryPages::body(no, world()).empty());
  }

  // The two commands: which memory, and what it is to say.
  MemoryPages pages;
  const auto edit = [&](const char* key, json value, const MemoryFacts* facts) {
    return pages.command(kEditMemory, json{{"edit", key}, {"value", std::move(value)}}, facts, 3);
  };
  const auto gone = [&](const char* key, const MemoryFacts* facts) {
    return pages.command(kDeleteMemory, json{{"delete", key}, {"confirm", true}}, facts, 4);
  };
  CHECK(pages.command(kDeleteMemory, json{{"delete", "2.lantern_keeper.k1"}}, world()) == "confirm_required");
  CHECK(gone("1.lantern_keeper.k1", world()) == "read_only");
  CHECK(gone("2.lantern_keeper.k7", world()) == "not_found");
  CHECK(gone("2.lantern_keeper.self", world()) == "invalid_value");
  CHECK(gone("2.lantern_keeper.k1", nullptr) == "not_now");
  CHECK(edit("2.lantern_keeper.k1", " \n", world()) == "empty");
  CHECK(edit("2.lantern_keeper.k1", std::string(201, 'a'), world()) == "too_long");
  CHECK(edit("2.lantern_keeper.talk", "Words.", world()) == "too_long");
  CHECK(edit("2.lantern_keeper.k1", 7, world()) == "invalid_value");
  CHECK(pages.command(kEditMemory, json::array(), world()) == "confirm_required");
  MemoryFacts busy = *world();
  busy.can_forget = false;
  CHECK(gone("2.lantern_keeper.k1", &busy) == "busy");
  CHECK(pages.take_requests().empty());
  CHECK(edit("2.lantern_keeper.summary", std::string(900, 'a'), world()).empty());
  CHECK(gone("2.lantern_keeper.talk", world()).empty());
  const auto r = pages.take_requests();
  REQUIRE(r.size() == 2);
  CHECK(r[0] == MemoryRequest{MemoryRequest::Kind::Change, 2, "lantern_keeper", 0, 3, "summary", std::string(900, 'a')});
  CHECK(r[1] == MemoryRequest{MemoryRequest::Kind::Change, 2, "lantern_keeper", 0, 4, "talk", {}});
  // How much one matters: a memory's alone, by one of the four words its column has.
  const auto weigh = [&](const char* key, json value, const MemoryFacts* facts) {
    return pages.command(kWeighMemory, json{{"weigh", key}, {"value", std::move(value)}}, facts, 5);
  };
  CHECK(weigh("2.lantern_keeper.summary", "Weighty", world()) == "invalid_value");
  CHECK(weigh("2.lantern_keeper.k1", "Heavy", world()) == "invalid_value");
  CHECK(weigh("2.lantern_keeper.k1", 2, world()) == "invalid_value");
  CHECK(weigh("2.lantern_keeper.k7", "Weighty", world()) == "not_found");
  CHECK(weigh("1.lantern_keeper.k1", "Weighty", world()) == "read_only");
  CHECK(pages.take_requests().empty());
  CHECK(weigh("2.lantern_keeper.k1", "Weighty", world()).empty());
  CHECK(pages.take_requests() ==
        std::vector<MemoryRequest>{MemoryRequest{MemoryRequest::Kind::Change, 2, "lantern_keeper", 0, 5, "k1", {}, Stays::Weighty}});
  const json four = MemoryPages::body(kWeightsTopic, nullptr);
  REQUIRE(four["choices"].size() == kStays);
  CHECK(four["choices"][0]["value"] == "Passing");
  CHECK(four["choices"][3]["value"] == "Never forgotten");
  // The last talk's lines are asked of the DLL as it is opened, once.
  f.transcripts.erase(11);
  pages.want({"memory.one/2.lantern_keeper.talk", "memory.one/2.lantern_keeper.k1"}, &f);
  pages.want({"memory.one/2.lantern_keeper.talk"}, &f);
  CHECK(pages.take_requests() ==
        std::vector<MemoryRequest>{MemoryRequest{MemoryRequest::Kind::Transcript, 2, {}, 11}});
}

// The owner, 2026-12-27: "allow a large sum of memories per NPC" (O283): all of them are listed, not the short list
// alone, and found by their words and by what they are about.
TEST_CASE("memory pages: every memory is listed, those beside the short list too, and counted before they are read") {
  MemoryFacts f = *world();
  MemberFacts& keeper = f.journeys[1].members[0];
  keeper.kept = 3;
  const auto rows = [&] { return MemoryPages::body("journal/2.lantern_keeper", &f)["memories"]["rows"]; };
  const auto listed = [&] {
    const json body = MemoryPages::body("memories/2", &f);
    for (const json& r : body["rows"]) {
      if (r["id"] == "2.lantern_keeper") return r;
    }
    return json();
  };
  CHECK(rows().size() == 3);
  CHECK(listed()["memories"] == "5 memories");
  KeepsakeFacts horse{"They lost their horse in the marsh.", Stays::Weighty, Learned::Told, "You", false, 700000, {}};
  horse.item = "k9";
  horse.subjects = {"horse", "marsh"};
  KeepsakeFacts bread = horse;
  bread.item = "k4";
  bread.text = "They bake their own bread.";
  bread.subjects.clear();
  keeper.others = {horse, bread};
  REQUIRE(rows().size() == 5);
  CHECK(rows()[3]["id"] == "2.lantern_keeper.k9");
  CHECK(rows()[3]["subjects"] == json::array({"horse", "marsh"}));
  CHECK(rows()[3]["stays"] == "Weighty");
  CHECK(rows()[3]["delete"] == "2.lantern_keeper.k9");
  CHECK_FALSE(rows()[4].contains("subjects"));
  CHECK(listed()["memories"] == "5 memories");
  CHECK(MemoryPages::body("memory.one/2.lantern_keeper.k9", &f).dump().find("What brings it back: horse, marsh.") !=
        std::string::npos);
  const auto newest = [&] { return MemoryPages::body("journal/2.lantern_keeper", &f).dump().find("of which the newest"); };
  CHECK(newest() == std::string::npos);
  keeper.kept = 1204;  // more than a page holds
  CHECK(newest() != std::string::npos);
  CHECK(listed()["memories"] == "1,206 memories");
  // 400 of the longest with their subjects are more than a topic holds (GraceUI's 256 KiB): the newest that fit stand.
  MemoryFacts many = f;
  KeepsakeFacts longest = horse;
  longest.text = std::string(200, 'm');
  longest.subjects = std::vector<std::string>(5, std::string(40, 's'));
  std::vector<KeepsakeFacts>& others = many.journeys[1].members[0].others;
  others.assign(400, longest);
  for (std::size_t i = 0; i < others.size(); ++i) others[i].item = "k" + std::to_string(900 - i);
  const json full = MemoryPages::body("journal/2.lantern_keeper", &many);
  CHECK(full.dump().size() <= 256 * 1024);
  CHECK(full["memories"]["rows"].size() > 250);
  CHECK(full["memories"]["rows"].size() < 403);
  CHECK(full["memories"]["rows"][3]["id"] == "2.lantern_keeper.k900");
  CHECK(full.dump().find("of which the newest") != std::string::npos);
  // They are read as a view turns to somebody, once, and again when it comes back.
  MemoryPages pages;
  const std::vector<MemoryRequest> asks = {MemoryRequest{MemoryRequest::Kind::Kept, 2, "lantern_keeper", 0}};
  pages.want({"journal/2.lantern_keeper"}, &f);
  CHECK(pages.take_requests() == asks);
  pages.want({"journal/2.lantern_keeper"}, &f);
  CHECK(pages.take_requests().empty());
  pages.want({"memories/2"}, &f);
  pages.want({"journal/2.lantern_keeper"}, &f);
  CHECK(pages.take_requests() == asks);
  pages.want({"journal/2.unmet_stranger"}, &f);  // nobody on the page: nothing is asked
  CHECK(pages.take_requests().empty());
}

// One who keeps memories of the Tarnished without ever having shown themselves: a witness's job (MEM §3.1, WHY§1515).
TEST_CASE("memory pages: a witness the Tarnished has never seen is on no page, by name, id or count (SP4, SP5)") {
  MemoryFacts f = *world();
  MemberFacts hidden;
  hidden.persona = "hidden_witness";
  hidden.name = "Halric Behind the Wall";
  hidden.journal = true;
  hidden.summary = "Someone spoke below, and I kept still.";
  hidden.disposition = -1;
  hidden.written_pt = 800000;
  hidden.keepsakes = {KeepsakeFacts{"They asked about the lamp.", Stays::Ordinary, Learned::Heard, "You", false, 790000, {},
                                    {}, "k1"}};
  hidden.struck = 1;
  hidden.here = true;
  for (JourneyFacts& j : f.journeys) {
    j.members.push_back(hidden);
    for (PastEvent& e : j.past) e.knew.push_back(hidden.persona);
    // Another's memory of them says "Someone else", whatever its own words tell.
    for (MemberFacts& m : j.members) {
      if (m.persona != "lantern_keeper") continue;
      KeepsakeFacts of{"Someone stood behind the wall.", Stays::Passing, Learned::Seen, hidden.name, false, 795000, {7, 12}};
      of.about_persona = hidden.persona;
      of.item = "k9";
      m.journal = true;
      m.keepsakes.push_back(of);
      m.lived.push_back(LivedFacts{"t9", LivedFacts::Kind::Sees, "I don't trust that wall.", 795000, hidden.name,
                                   hidden.persona});
    }
  }
  const auto told = [&](const MemoryFacts& facts) {
    std::vector<std::string> topics = {std::string(kJourneysTopic), std::string(kWorldTopic), std::string(kNearbyTopic),
                                       std::string(kNowTopic), std::string(kRecentTopic),
                                       std::string(kMemoryStateTopic), "conversation/7", "conversation/12",
                                       "journal/1.hidden_witness", "journal/2.hidden_witness",
                                       "journal/1.lantern_keeper", "journal/2.lantern_keeper",
                                       "memory.one/2.lantern_keeper.k9", "memory.one/2.lantern_keeper.t9",
                                       "memory.one/2.hidden_witness.k1", "memory.one/2.hidden_witness.summary",
                                       "journey.step/1.p.lantern_keeper", "journey.step/1.e.105",
                                       "journey.step/1.p.hidden_witness"};
    for (const std::string_view family : {kPastFamily, kConversationsFamily, kMemoriesFamily, kJourneyGraphFamily}) {
      topics.push_back(std::string(family) + "/1");
      topics.push_back(std::string(family) + "/2");
    }
    std::vector<std::string> out;
    for (const std::string& t : topics) {
      const std::string body = MemoryPages::body(t, &facts).dump();
      if (body.find("Halric") != std::string::npos || body.find("hidden_witness") != std::string::npos)
        out.push_back(t);
    }
    return out;
  };
  CHECK(told(f) == std::vector<std::string>{});
  // The counts are as without them.
  CHECK(MemoryPages::body(kJourneysTopic, &f).dump() == MemoryPages::body(kJourneysTopic, world()).dump());
  CHECK(MemoryPages::body("memories/2", &f)["rows"].size() == MemoryPages::body("memories/2", world())["rows"].size());
  const auto one = [&f](const char* key) { return MemoryPages::body(std::string("memory.one/").append(key), &f).dump(); };
  CHECK(one("2.lantern_keeper.k9").find("About: Someone else.") != std::string::npos);
  CHECK(one("2.lantern_keeper.t9").find("How they see someone else") != std::string::npos);
  // Seen once, they are listed, and named.
  for (JourneyFacts& j : f.journeys) {
    for (MemberFacts& m : j.members) {
      if (m.persona == hidden.persona) m.seen = 1;
    }
  }
  CHECK(MemoryPages::body("journal/2.hidden_witness", &f)["memories"]["rows"][0]["text"] ==
        "Someone spoke below, and I kept still.");
  CHECK(one("2.lantern_keeper.k9").find("About: Halric Behind the Wall.") != std::string::npos);
  CHECK(one("2.lantern_keeper.t9").find("How they see Halric Behind the Wall") != std::string::npos);
  CHECK(MemoryPages::body("memories/2", &f)["rows"].size() == 2);
}

TEST_CASE("memory pages: Nearby shows the met NPCs perceived now, with no number") {
  const json n = MemoryPages::body(kNearbyTopic, world());
  REQUIRE(n["rows"].size() == 1);
  CHECK(n["rows"][0]["name"] == "Oswin the Lamplighter");
  CHECK(n["rows"][0]["state"] == "Here");
  CHECK(n["rows"][0]["disposition"] == std::string(disposition_word(1)));  // in a word
  MemoryFacts none = *world();
  none.journeys[1].members[0].journal = false;  // no journal on this journey yet
  CHECK_FALSE(MemoryPages::body(kNearbyTopic, &none)["rows"][0].contains("disposition"));
  CHECK(MemoryPages::body(kNearbyTopic, nullptr)["rows"].empty());
}

TEST_CASE("memory pages: Happening now names who is met, a card by its words, and anyone else as a stranger") {
  const json n = MemoryPages::body(kNowTopic, world());
  REQUIRE(n["rows"].size() == 4);
  const auto row = [&](std::size_t i) {
    return n["rows"][i]["who"].get<std::string>() + ": " + n["rows"][i]["what"].get<std::string>();
  };
  CHECK(row(0) == "Marsh guard: Struck you");
  CHECK(row(1) == "Someone: Turned on you");  // the ferry warden, not met on this journey: as any stranger (SP5)
  CHECK(row(2) == "Oswin the Lamplighter: Badly hurt");
  CHECK(row(3) == "You: Mounted");
  CHECK_FALSE(n["rows"][0].contains("when"));
  CHECK(MemoryPages::body(kNowTopic, nullptr)["rows"].empty());
}

TEST_CASE("memory pages: Recent events, newest first with the play time; an unmet person's own is left out") {
  const json n = MemoryPages::body(kRecentTopic, world());
  REQUIRE(n["rows"].size() == 4);  // the first sight of the ferry warden is not told, nor counted
  CHECK(n["rows"][0] == json{{"id", "0"}, {"who", "Oswin the Lamplighter"}, {"what", "Spoke with you"},
                             {"when", play_clock(720000)}});
  CHECK(n["rows"][1]["what"] == "Fought beside you");
  CHECK(n["rows"][2]["what"] == "Won a great fight");
  CHECK(n["rows"][3]["who"] == "You");
  CHECK(n.dump().find("warden") == std::string::npos);
  CHECK(MemoryPages::body(kRecentTopic, nullptr)["rows"].empty());
}

TEST_CASE("memory pages: the event cards' words, their bounds, and the open journey alone") {
  MemoryFacts f = *world();
  const auto told = [&](proto::SeenEvent e) -> std::string {
    e.journey = f.current;
    f.seen.now = {e};
    const json rows = MemoryPages::body(kNowTopic, &f)["rows"];
    return rows.empty() ? "" : rows[0]["who"].get<std::string>() + ": " + rows[0]["what"].get<std::string>();
  };
  using proto::SeenActor;
  using proto::SeenKind;
  const SeenActor me{SeenActor::Kind::Tarnished, "", ""}, keeper{SeenActor::Kind::Persona, "lantern_keeper", ""};
  const SeenActor stranger{SeenActor::Kind::Other, "", ""}, warden{SeenActor::Kind::Persona, "ferry_warden", ""};
  const auto ev = [](SeenKind k, SeenActor who, SeenActor other = {}) {
    proto::SeenEvent e;
    e.kind = k;
    e.who = std::move(who);
    e.other = std::move(other);
    return e;
  };
  proto::SeenEvent e = ev(SeenKind::Struck, me);
  CHECK(told(e) == "You: Were hurt");  // no one named: not known, or no one at all
  e.unseen = true;
  CHECK(told(e) == "Something unseen: Struck you");
  e.unseen = false;
  e.hard = true;
  e.other = keeper;
  CHECK(told(e) == "Oswin the Lamplighter: Struck you hard");
  CHECK(told(ev(SeenKind::Struck, stranger, me)) == "Someone: Struck by you");
  CHECK(told(ev(SeenKind::Struck, stranger, keeper)) == "Someone: Was struck");
  CHECK(told(ev(SeenKind::Engaged, stranger, keeper)) == "Someone: Began a fight");
  e = ev(SeenKind::Disengaged, stranger, me);
  CHECK(told(e) == "Someone: Gave up the fight");
  e.fled = true;
  CHECK(told(e) == "Someone: Fled the fight");
  e = ev(SeenKind::PersonaDied, keeper);
  CHECK(told(e) == "Oswin the Lamplighter: Died");
  e.by_tarnished = true;
  CHECK(told(e) == "Oswin the Lamplighter: Died by your hand");
  // A stranger with a profile and one without read the same; what only the first has is not told.
  for (const SeenKind k : {SeenKind::Struck, SeenKind::LowHp, SeenKind::Engaged, SeenKind::Fell,
                           SeenKind::CritLanded}) {
    CHECK(told(ev(k, warden, me)) == told(ev(k, stranger, me)));
  }
  for (const SeenKind k : {SeenKind::PersonaSeen, SeenKind::PersonaAttacked, SeenKind::PersonaDied,
                           SeenKind::FoughtBeside, SeenKind::NativeTalk}) {
    CHECK(told(ev(k, warden)).empty());
    CHECK_FALSE(told(ev(k, keeper)).empty());
  }
  // At most kNowRows and kRecentRows, and nothing of another journey.
  f.seen.now.assign(20, ev(SeenKind::Mounted, me));
  f.seen.recent.assign(20, ev(SeenKind::PlayerDied, me));
  CHECK(MemoryPages::body(kNowTopic, &f)["rows"].empty());
  for (auto* list : {&f.seen.now, &f.seen.recent}) {
    for (proto::SeenEvent& s : *list) s.journey = f.current;
  }
  CHECK(MemoryPages::body(kNowTopic, &f)["rows"].size() == kNowRows);
  CHECK(MemoryPages::body(kRecentTopic, &f)["rows"].size() == kRecentRows);
}

TEST_CASE("memory pages: the forgets, confirmed, on the open journey only, through the one command path") {
  MemoryPages pages;
  const json yes = {{"confirm", true}};
  CHECK(pages.command(kForgetNpc, json{{"id", "2.lantern_keeper"}}, world()) == "confirm_required");
  CHECK(pages.command(kForgetNpc, json{{"id", "1.lantern_keeper"}, {"confirm", true}}, world()) == "read_only");
  CHECK(pages.command(kForgetNpc, json{{"id", "2.ferry_warden"}, {"confirm", true}}, world()) == "not_found");
  CHECK(pages.command(kForgetNpc, json{{"id", "2/lantern_keeper"}, {"confirm", true}}, world()) == "invalid_value");
  CHECK(pages.command(kForgetJourney, yes, nullptr) == "not_now");
  MemoryFacts busy = *world();
  busy.can_forget = false;
  CHECK(pages.command(kForgetJourney, yes, &busy) == "busy");
  CHECK(pages.take_requests().empty());
  CHECK(pages.command(kForgetNpc, json{{"id", "2.lantern_keeper"}, {"confirm", true}}, world(), 4).empty());
  CHECK(pages.command(kForgetJourney, yes, world(), 5).empty());
  const auto r = pages.take_requests();
  REQUIRE(r.size() == 2);
  CHECK(r[0] == MemoryRequest{MemoryRequest::Kind::ForgetNpc, 2, "lantern_keeper", 0, 4});
  CHECK(r[1] == MemoryRequest{MemoryRequest::Kind::ForgetJourney, 2, "", 0, 5});
}

TEST_CASE("memory pages: World tells the changes that hold, and who met on this journey has heard of each") {
  const json b = MemoryPages::body(kWorldTopic, world());
  REQUIRE(b["changes"]["items"].size() == 2);
  CHECK(b["changes"]["items"][0]["label"] == "The fall of the tower's keeper");
  CHECK(b["changes"]["items"][0]["value"] == "The one who kept the old tower is dead, and its door stands open.");
  // The ferry's warden has heard too, and is not met on this journey: neither named nor counted (SP4, SP5).
  CHECK(b["heard"]["items"] ==
        json::array({json{{"label", "The fall of the tower's keeper"}, {"value", "Believed by Oswin the Lamplighter."}},
                     json{{"label", "The marsh road under water"}, {"value", "Heard as talk by Oswin the Lamplighter."}}}));
  CHECK(b.dump().find("Merrit") == std::string::npos);
  CHECK(world()->heard_of() == std::vector<std::string>{"lantern_keeper"});
  // On their own card, of the journey being played alone: an earlier one's news is not today's.
  const json now = how(*world(), 2, "lantern_keeper");
  REQUIRE(now["heard"]["items"].size() == 2);
  CHECK(now["heard"]["items"][1] == json{{"label", "The marsh road under water"}, {"value", "Has heard talk of it"}});  // one person's own
  CHECK(how(*world(), 1, "lantern_keeper")["heard"]["items"].empty());
  // Someone seen to fall hears nothing more, and nothing is told before a character is loaded.
  MemoryFacts f = *world();
  for (JourneyFacts& j : f.journeys) {
    for (MemberFacts& m : j.members) m.fell = true;
  }
  CHECK(MemoryPages::body(kWorldTopic, &f)["heard"]["items"].empty());
  CHECK(f.heard_of().empty());
  CHECK(MemoryPages::body(kWorldTopic, nullptr)["changes"]["items"].empty());
}

TEST_CASE("memory pages: through the space: greyed at the title, and the forget answered") {
  Space s;
  SpaceFacts title;
  CHECK(s.body("space.state", title)["greyed"]["history.memories"] == "Load a character to see this.");
  CHECK_FALSE(s.body("space.state", title).contains("settings"));
  // With They remember you off, loading a character would show nothing: the words name the setting.
  s.set_value("features.memory", false);
  const json off = s.body("space.state", title);
  CHECK(off["greyed"]["history.memories"] ==
        "They remember you is off, on Behaviour › Awareness. Turn it on, then load your character.");
  // Each page so greyed links to the setting's row, and no other does.
  CHECK(off["settings"].size() == 5);
  for (const auto& [page, key] : off["settings"].items()) {
    CHECK(key == "features.memory");
    CHECK(off["greyed"][page] == off["greyed"]["history.memories"]);
  }
  s.set_value("features.memory", true);
  SpaceFacts f;
  f.memory = world();
  CHECK_FALSE(s.body("space.state", f)["greyed"].contains("history.memories"));
  const json args = {{"confirm", true}};
  const std::string frame =
      json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 9}, {"name", kForgetJourney}, {"args", args}}.dump();
  // Taken, and answered once the store has done it: "ok" is never said of a forget that did not happen.
  using Forgot = Space::Forgot;
  const auto ends = [&](std::uint64_t reply, Forgot how) {
    CHECK(s.command(frame, f, reply).empty());
    const auto asked = s.take_memory_requests();
    REQUIRE(asked.size() == 1);
    CHECK(s.take_answers().empty());
    s.forgotten(asked[0].ask, how);
    const auto out = s.take_answers();
    REQUIRE(out.size() == 1);
    CHECK(out[0].first == reply);
    s.forgotten(asked[0].ask, how);  // once
    CHECK(s.take_answers().empty());
    return json::parse(out[0].second);
  };
  const json done = ends(31, Forgot::Done);
  CHECK(done["ok"] == true);
  CHECK(done["id"] == 9);
  const json busy = ends(32, Forgot::Refused);  // a conversation opened meanwhile
  CHECK(busy["error"] == "busy");
  CHECK(busy["detail"] == "Not while someone is talking, or memory is busy.");
  const json failed = ends(33, Forgot::Failed);
  CHECK(failed["error"] == "internal");
  CHECK(failed["detail"] ==
        "Nothing was forgotten: EldenNet could not write to its folder. Check that the drive has room, then try again.");
  // One memory's change is answered in its own words (O282).
  const auto one = [&](const char* name, const json& a, Forgot how) {
    CHECK(s.command(json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 9}, {"name", name}, {"args", a}}.dump(), f,
                    40).empty());
    const auto asked = s.take_memory_requests();
    REQUIRE(asked.size() == 1);
    CHECK(asked[0].kind == MemoryRequest::Kind::Change);
    s.forgotten(asked[0].ask, how);
    const auto out = s.take_answers();
    REQUIRE(out.size() == 1);
    return json::parse(out[0].second);
  };
  const json k1 = {{"delete", "2.lantern_keeper.k1"}, {"confirm", true}};
  CHECK(one("memory.delete", k1, Forgot::Done)["ok"] == true);
  CHECK(one("memory.edit", {{"edit", "2.lantern_keeper.k1"}, {"value", "They brought oil."}}, Forgot::Done)["ok"] == true);
  CHECK(one("memory.weigh", {{"weigh", "2.lantern_keeper.k1"}, {"value", "Passing"}}, Forgot::Done)["ok"] == true);
  const json gone = one("memory.delete", k1, Forgot::Gone);
  CHECK(gone["error"] == "not_now");  // a word that GraceUI passes on
  CHECK(gone["detail"] == "They do not remember this any more.");
  CHECK(one("memory.delete", k1, Forgot::Failed)["detail"] ==
        "Nothing was changed: EldenNet could not write to its folder. Check that the drive has room, then try again.");
  const json refused = json::parse(s.command(frame, title));
  CHECK(refused["error"] == "not_now");
  // Refusals of our own go out as one of GraceUI's words too, with the reason: another word is a fault to it, and the
  // player would read "Something went wrong".
  const auto said = [&](const char* name, const json& a) {
    return json::parse(s.command(
        json{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 9}, {"name", name}, {"args", a}}.dump(), f, 40));
  };
  const json early = said("memory.forget_npc", {{"id", "1.lantern_keeper"}, {"confirm", true}});
  CHECK(early["error"] == "not_now");
  CHECK(early["detail"] == "An earlier journey is read only.");
  const json nobody = said("memory.forget_npc", {{"id", "2.ferry_warden"}, {"confirm", true}});
  CHECK(nobody["error"] == "not_now");
  CHECK(nobody["detail"] == "They are not on this page any more.");
  const json never = said("memory.delete", {{"delete", "2.lantern_keeper.k7"}, {"confirm", true}});
  CHECK(never["error"] == "not_now");
  CHECK(never["detail"] == "They do not remember this any more.");
}

TEST_CASE("memory pages: what a page showed of someone goes with the Forget, whether it is open or opened again") {
  const auto sub = [](std::string_view topic, std::string_view t = "sub") {
    return json{{"v", 1}, {"t", t}, {"space", "eldennet"}, {"id", 0}, {"topic", topic}}.dump();
  };
  Space s;
  MemoryFacts lived = *world();
  SpaceFacts f;
  f.memory = &lived;
  std::vector<std::string> frames;
  const auto bodies = [&](std::uint64_t now) {
    frames.clear();
    s.collect(f, now, frames);
    std::map<std::string, json> out;
    for (const std::string& frame : frames) {
      const json j = json::parse(frame);
      if (j["t"] == "state") out[j["topic"]] = j["body"];
    }
    return out;
  };
  s.watched(sub("conversation/12"));
  s.watched(sub("journal/1.lantern_keeper"));
  s.watched(sub("conversation/404"));  // nobody's: never said anything of
  const auto before = bodies(0);
  REQUIRE(before.size() == 2);
  CHECK_FALSE(before.at("conversation/12")["lines"].empty());
  s.unwatched(sub("journal/1.lantern_keeper", "unsub"));
  for (JourneyFacts& j : lived.journeys) {
    std::erase_if(j.conversations, [](const ConversationFacts& c) { return c.persona == "lantern_keeper"; });
    std::erase_if(j.members, [](const MemberFacts& m) { return m.persona == "lantern_keeper"; });
  }
  // The open page is emptied, once: GraceUI's server would hold the words otherwise, for whoever opens it next.
  CHECK(bodies(1000) == std::map<std::string, json>{{"conversation/12", json::object()}});
  CHECK(bodies(2000).empty());
  s.watched(sub("journal/1.lantern_keeper"));
  CHECK(bodies(3000) == std::map<std::string, json>{{"journal/1.lantern_keeper", json::object()}});
}

TEST_CASE("memory pages: the member keys") {
  CHECK(MemoryPages::member_key("2.lantern_keeper") == std::pair<std::uint16_t, std::string>{2, "lantern_keeper"});
  CHECK_FALSE(MemoryPages::member_key("lantern_keeper"));
  CHECK_FALSE(MemoryPages::member_key("0.lantern_keeper"));
  CHECK_FALSE(MemoryPages::member_key("2."));
  CHECK_FALSE(MemoryPages::member_key("2.Lantern"));
  CHECK(play_clock(0) == "0 min");
  CHECK(play_clock(59 * 60000 + 59999) == "59 min");
  CHECK(play_clock(3600000 + 2 * 60000) == "1 h 02");
  CHECK(play_clock(41 * 3600000ull + 12 * 60000) == "41 h 12");  // no clock's time can be taken for it
  CHECK(disposition_word(-2) == "Hostile");
  CHECK(MemoryPages::owns("journal/2.x"));
  CHECK_FALSE(MemoryPages::owns("journals/2"));
}

TEST_CASE("memory pages: a stored event's moment, from its kind, subject, payload and perception alone") {
  const auto talk = moment_of(5, 61000, "ConversationEnded", "persona:kale", R"({"reason":"idle","committed":4})", false);
  REQUIRE(talk);
  CHECK(talk->kind == MomentFacts::Kind::Talk);
  CHECK(talk->persona == "kale");
  CHECK(talk->lines == 4);
  CHECK(talk->pt == 61000);
  CHECK(talk->conv == 0);  // the event names no conversation
  const auto in_conv =
      moment_of(5, 61000, "ConversationEnded", "persona:kale", R"({"reason":"idle","committed":4})", false, 31);
  REQUIRE(in_conv);
  CHECK(in_conv->conv == 31);
  const auto beside = moment_of(6, 0, "FoughtBeside", "persona:kale", R"({"boss":900})", false);
  REQUIRE(beside);
  CHECK(beside->foe == 900);
  const auto fell = moment_of(7, 0, "PersonaDied", "persona:boc", R"({"by_player":true})", true);
  REQUIRE(fell);
  CHECK(fell->by_player);
  CHECK_FALSE(moment_of(7, 0, "PersonaDied", "persona:boc", R"({"by_player":true})", false));  // unseen (SP7)
  // A fight is no moment: the foes are read from their fights (fight_of, foes_of; S14.3.f).
  CHECK_FALSE(moment_of(8, 0, "BossFightEnded", "", R"({"bars":[900,901],"outcome":"Victory"})", true));
  CHECK_FALSE(moment_of(9, 0, "ConversationEnded", "player", "{}", false));  // no persona
  // A sighting and a stage change: never drawn, for the quest steps alone.
  const auto sighted = moment_of(9, 0, "PersonaSeen", "persona:kale", R"({"stage":"mad"})", true);
  REQUIRE(sighted);
  CHECK(sighted->kind == MomentFacts::Kind::Seen);
  CHECK(sighted->stage == "mad");
  CHECK_FALSE(moment_of(9, 0, "PersonaSeen", "npc:12", "{}", true));  // no persona
  const auto moved = moment_of(9, 0, "StageChanged", "persona:kale", R"({"from":"base","to":"mad"})", false);
  REQUIRE(moved);
  CHECK(moved->kind == MomentFacts::Kind::Changed);
  CHECK(moved->stage == "mad");
  CHECK(moved->from == "base");
  const auto fell_at = moment_of(7, 0, "PersonaDied", "persona:boc", R"({"by_player":false,"stage":"duel"})", true);
  REQUIRE(fell_at);
  CHECK(fell_at->stage == "duel");
  CHECK(fell_at->line.empty());  // add_quest_steps' to set
  const auto bad = moment_of(10, 0, "ConversationEnded", "persona:kale", "not json", false);
  REQUIRE(bad);
  CHECK(bad->lines == 0);
  CHECK_FALSE(bad->meeting);
}

TEST_CASE("memory pages: a fight's start or end, from its kind, payload, perception and region alone") {
  const auto start = fight_of(1, 10, "BossFightStarted", R"({"bars":[900,0,901]})", true, "lakeside");
  REQUIRE(start);
  CHECK(*start == FightEvent{1, 10, true, false, true, {900, 901}, "lakeside", false});  // a bar of no name id dropped
  const auto won = fight_of(2, 20, "BossFightEnded", R"({"bars":[900],"outcome":"Victory"})", false, "");
  REQUIRE(won);
  CHECK(won->won);
  CHECK_FALSE(won->start);
  CHECK_FALSE(won->seen);  // kept as read: foes_of judges it
  CHECK_FALSE(fight_of(3, 30, "BossFightEnded", R"({"bars":[900],"outcome":"Death"})", true, "")->won);
  CHECK(fight_of(4, 40, "BossFightEnded", "not json", true, "")->bars.empty());
  CHECK_FALSE(fight_of(5, 50, "FoughtBeside", R"({"boss":900})", true, ""));
}

namespace {

FightEvent fight(std::uint64_t id, bool start, std::vector<std::int64_t> bars, bool won = false, bool seen = true,
                 std::string region = "") {
  return FightEvent{id, id * 1000, start, won, seen, std::move(bars), std::move(region), false};
}

std::vector<std::string> node_ids(const json& body) {
  std::vector<std::string> out;
  for (const json& n : body["nodes"]) out.push_back(n["id"].get<std::string>());
  return out;
}

}  // namespace

TEST_CASE("memory pages: a journey's foes from its fights: a great foe by its entry, the others by their bars") {
  // The entries: bar 900 is the gate's warden, and bar 800 two great foes, one by the lake and one elsewhere.
  const FoeEntries entries = [](std::span<const std::int64_t> bars,
                                std::string_view region) -> std::optional<FoeEntry> {
    if (std::find(bars.begin(), bars.end(), 900) != bars.end()) {
      return FoeEntry{"gate_warden", "A warden at the gate", "It held the gate.", "The gate is yours."};
    }
    if (std::find(bars.begin(), bars.end(), 800) != bars.end()) {
      if (region == "lakeside") return FoeEntry{"lake_knight", "A knight by the lake", "It waited.", ""};
      return FoeEntry{"hall_knight", "A knight in the hall", "It waited.", ""};
    }
    return std::nullopt;
  };
  std::vector<FightEvent> fights = {
      fight(1, true, {900}), fight(2, false, {900}),                      // a try
      fight(3, true, {900, 901}), fight(4, false, {900}, true),           // its fall, with a second bar
      fight(5, true, {900}), fight(6, false, {900}, true),                // fought again: nothing more
      fight(7, true, {500}), fight(8, false, {500}, true),                // another foe, felled at the first try
      fight(9, true, {500}), fight(10, false, {500}),                     // another of the same bar, still standing
      fight(11, true, {600}, false, false), fight(12, false, {600}, true),  // a start unseen: its seen fall stands alone
      fight(13, false, {700}),                                            // an end alone, no fall: nothing
      fight(14, true, {}), fight(15, false, {}, true),                    // no bar: nothing
      fight(16, false, {400}, true, false),                               // a fall not perceived (SP7): nothing
      fight(17, true, {800}, false, true, "lakeside"), fight(18, false, {800}, true, true, "lakeside"),
      fight(19, true, {800}, false, true, "hall"),
  };
  fights[3].pictured = true;
  const std::vector<FoeFacts> foes = foes_of(fights, entries);
  REQUIRE(foes.size() == 6);
  FoeFacts warden;
  warden.key = "gate_warden";
  warden.great = true;
  warden.title = "A warden at the gate";
  warden.faced = "It held the gate.";
  warden.felled = "The gate is yours.";
  warden.bars = {900, 901};
  warden.first_id = 1;
  warden.first_pt = 1000;
  warden.faced_times = 2;
  warden.tries = 1;
  warden.felled_id = 4;
  warden.felled_pt = 4000;
  warden.pictured = true;
  CHECK(foes[0] == warden);
  CHECK(foes[1].key == "b500");
  CHECK_FALSE(foes[1].great);
  CHECK(foes[1].faced_times == 1);
  CHECK(foes[1].tries == 0);
  CHECK(foes[1].felled_id == 8u);
  CHECK(foes[2].key == "b500_2");
  CHECK(foes[2].faced_times == 1);
  CHECK(foes[2].tries == 1);
  CHECK_FALSE(foes[2].felled_id);
  CHECK(foes[3].key == "b600");
  CHECK(foes[3].faced_times == 0);
  CHECK(foes[3].first_id == 12);
  CHECK(foes[3].felled_id == 12u);
  CHECK(foes[4].key == "lake_knight");  // the same bar, by region
  CHECK(foes[4].region == "lakeside");
  CHECK(foes[4].felled_id == 18u);
  CHECK(foes[5].key == "hall_knight");
  CHECK_FALSE(foes[5].felled_id);
  CHECK(foes_of(fights, FoeEntries{})[0].key == "b900");  // no entries: every foe is another
  CHECK(foes_of({}, entries).empty());
}

TEST_CASE("memory pages: the foes are drawn whatever the moments, and count within GraceUI's nodes") {
  // A journey with no person met but a foe fought: drawn, its foes alone.
  MemoryFacts f = *world();
  f.journeys[0].moments.clear();
  f.journeys[0].members.clear();
  const json g = MemoryPages::body("journey.graph/1", &f);
  CHECK(node_ids(g) == std::vector<std::string>{"f/tower_sentinel", "f/b7100"});
  CHECK(g["links"] == json::array());
  // A great foe whose key cannot name a step is left out; with nothing else, nothing is published.
  f.journeys[0].foes.resize(1);
  f.journeys[0].foes[0].key = "Tower";
  CHECK(MemoryPages::body("journey.graph/1", &f) == json::object());
  // An other foe not yet felled is not drawn.
  f.journeys[0].foes[0] = world()->journeys[0].foes[1];
  f.journeys[0].foes[0].felled_id.reset();
  f.journeys[0].foes[0].felled_pt.reset();
  CHECK(MemoryPages::body("journey.graph/1", &f) == json::object());
}

TEST_CASE("memory pages: a talk is a meeting by MEM's rule, a native talk always, each with the stage it recorded") {
  // A line of the NPC's committed: the conversation's lines less the Tarnished's (en-core's facts).
  const auto met = moment_of(5, 0, "ConversationEnded", "persona:kale",
                             R"({"committed":4,"player_lines":3,"stage":"door"})", false);
  REQUIRE(met);
  CHECK(met->meeting);
  CHECK(met->stage == "door");
  const auto silent = moment_of(6, 0, "ConversationEnded", "persona:kale",
                                R"({"committed":2,"player_lines":2,"stage":"door"})", false);
  REQUIRE(silent);
  CHECK_FALSE(silent->meeting);
  CHECK(silent->stage == "door");
  const auto native = moment_of(7, 0, "NativeTalkEnded", "persona:kale", R"({"held_ms":900,"stage":"base"})", false);
  REQUIRE(native);
  CHECK(native->kind == MomentFacts::Kind::Native);
  CHECK(native->meeting);
  CHECK(native->stage == "base");
  CHECK_FALSE(moment_of(8, 0, "NativeTalkEnded", "npc:12", R"({"held_ms":900})", false));  // no persona
  const auto odd = moment_of(9, 0, "ConversationEnded", "persona:kale", R"({"committed":"4","stage":7})", false);
  REQUIRE(odd);
  CHECK_FALSE(odd->meeting);
  CHECK(odd->stage.empty());
}

namespace {

MomentFacts moment(MomentFacts::Kind kind, std::uint64_t id, std::string persona, std::string stage, bool meeting) {
  MomentFacts m;
  m.kind = kind;
  m.id = id;
  m.pt = id * 60000;
  m.persona = std::move(persona);
  m.stage = std::move(stage);
  m.meeting = meeting;
  return m;
}

// Invented Journey lines: the lamplighter's base stage and their door; the warden's stage has none.
std::optional<StageLine> invented_lines(std::string_view persona, std::string_view stage) {
  if (persona == "lantern_keeper" && stage == "base") return StageLine{"A lamp by the road", "They met by a lamp.", true};
  if (persona == "lantern_keeper" && stage == "door") return StageLine{"The shut door", "The lamplighter found it shut."};
  if (persona == "lantern_keeper" && stage == "blank") return StageLine{"", "No title."};
  using On = StageLine::On;
  if (persona == "ferry_warden" && stage == "behind_bars") {
    return StageLine{"Behind the bars", "The warden was seen behind bars.", false, On::Seen};
  }
  if (persona == "ferry_warden" && stage == "burnt") {
    return StageLine{"The pyre", "The warden's pyre was lit before the Tarnished.", false, On::Event};
  }
  if (persona == "ferry_warden" && stage == "duel") {
    return StageLine{"The duel", "The warden challenged the Tarnished.", false, On::Meeting, "The warden fell in the duel."};
  }
  return std::nullopt;
}

using K = MomentFacts::Kind;

std::vector<MomentFacts> stage_moments() {
  std::vector<MomentFacts> v = {
      moment(K::Native, 1, "lantern_keeper", "base", true),  // the first meeting, in the game's own dialogue
      moment(K::Talk, 2, "lantern_keeper", "base", true),
      moment(K::Talk, 3, "lantern_keeper", "door", false),   // no line of theirs: not a meeting
      moment(K::Talk, 4, "lantern_keeper", "door", true),
      moment(K::Beside, 5, "lantern_keeper", "", false),
      moment(K::Talk, 6, "lantern_keeper", "door", true),    // the stage met already
      moment(K::Talk, 7, "ferry_warden", "base", true),      // no Journey line
      moment(K::Talk, 8, "lantern_keeper", "blank", true),   // a line with no title shows nothing
  };
  v[3].pictured = true;
  return v;
}

}  // namespace

TEST_CASE("memory pages: a quest step comes before the first meeting at a stage with a Journey line, never otherwise") {
  std::vector<MomentFacts> v = stage_moments();
  add_quest_steps(v, invented_lines);
  std::vector<std::pair<K, std::uint64_t>> got;
  for (const MomentFacts& m : v) got.emplace_back(m.kind, m.id);
  // The native talk is gone, its stage's step kept; the door's step before the meeting it was seen at.
  CHECK(got == std::vector<std::pair<K, std::uint64_t>>{{K::Stage, 1}, {K::Talk, 2}, {K::Talk, 3}, {K::Stage, 4},
                                                        {K::Talk, 4}, {K::Beside, 5}, {K::Talk, 6}, {K::Talk, 7},
                                                        {K::Talk, 8}});
  CHECK(v[0].title == "A lamp by the road");
  CHECK(v[0].line == "They met by a lamp.");
  CHECK(v[0].base);  // the base stage's: the person's card, never a step (WHY§1123)
  CHECK_FALSE(v[3].base);
  CHECK(v[0].pt == 60000);
  CHECK(v[0].persona == "lantern_keeper");
  // The meeting's picture is the quest step's, not shown twice.
  CHECK(v[3].pictured);
  CHECK_FALSE(v[4].pictured);
  CHECK(v[3].title == "The shut door");
  // A base stage's line takes no picture: its meeting keeps its own.
  std::vector<MomentFacts> first = {moment(K::Talk, 2, "lantern_keeper", "base", true)};
  first[0].pictured = true;
  add_quest_steps(first, invented_lines);
  REQUIRE(first.size() == 2);
  CHECK_FALSE(first[0].pictured);
  CHECK(first[1].pictured);
  // A base stage that refuses talk may stand at the first sighting: still the person's card, and no picture.
  std::vector<MomentFacts> asleep = {moment(K::Seen, 2, "sleeper", "asleep", false),
                                     moment(K::Seen, 3, "sleeper", "asleep", false),
                                     moment(K::Talk, 4, "sleeper", "awake", true)};
  asleep[0].pictured = true;
  add_quest_steps(asleep, [](std::string_view, std::string_view stage) -> std::optional<StageLine> {
    if (stage != "asleep") return std::nullopt;
    return StageLine{"The sleeper", "A man slept by the falls.", true, StageLine::On::Seen};
  });
  REQUIRE(asleep.size() == 2);
  CHECK(asleep[0].kind == K::Stage);
  CHECK(asleep[0].id == 2);
  CHECK(asleep[0].base);
  CHECK_FALSE(asleep[0].pictured);
  CHECK(asleep[1].kind == K::Talk);
  // No lines at all: the native talks go, nothing is added.
  std::vector<MomentFacts> none = stage_moments();
  add_quest_steps(none, StageLines());
  CHECK(none.size() == 7);
  CHECK(std::none_of(none.begin(), none.end(),
                     [](const MomentFacts& m) { return m.kind == K::Native || m.kind == K::Stage; }));
}

TEST_CASE("memory pages: a sighting's step, a stage change's, and the fell line of the stage a death recorded (K72)") {
  std::vector<MomentFacts> v = {
      moment(K::Talk, 1, "ferry_warden", "behind_bars", false),    // no line of theirs: no meeting, no sighting
      moment(K::Talk, 2, "ferry_warden", "burnt", true),           // an event stage's stands at its change alone
      moment(K::Seen, 3, "ferry_warden", "behind_bars", false),    // the first sighting at it
      moment(K::Seen, 4, "ferry_warden", "behind_bars", false),    // stood already
      moment(K::Changed, 5, "ferry_warden", "burnt", false),       // it became theirs in play
      moment(K::Seen, 6, "ferry_warden", "burnt", false),          // the change's stage: not at a sighting
  };
  v[2].pictured = true;
  v[4].pictured = true;
  add_quest_steps(v, invented_lines);
  std::vector<std::pair<K, std::uint64_t>> got;
  for (const MomentFacts& m : v) got.emplace_back(m.kind, m.id);
  CHECK(got == std::vector<std::pair<K, std::uint64_t>>{{K::Talk, 1}, {K::Talk, 2}, {K::Stage, 3}, {K::Stage, 5}});
  CHECK(v[2].title == "Behind the bars");
  CHECK(v[2].pictured);  // the picture taken at the sighting
  CHECK(v[3].title == "The pyre");
  CHECK(v[3].pictured);
  // A sighting's stage stands at a meeting that comes first.
  std::vector<MomentFacts> met = {moment(K::Talk, 1, "ferry_warden", "behind_bars", true),
                                  moment(K::Seen, 2, "ferry_warden", "behind_bars", false)};
  add_quest_steps(met, invented_lines);
  REQUIRE(met.size() == 2);
  CHECK(met[0].kind == K::Stage);
  CHECK(met[0].id == 1);
  // A meeting's stage never stands at a sighting; a change stands only an event stage's.
  std::vector<MomentFacts> talk = {moment(K::Seen, 1, "lantern_keeper", "door", false),
                                   moment(K::Changed, 2, "lantern_keeper", "door", false),
                                   moment(K::Changed, 3, "ferry_warden", "behind_bars", false)};
  add_quest_steps(talk, invented_lines);
  CHECK(talk.empty());
  // The fell line: the stage the death recorded; or, when it has none, the stage it moved from within the window.
  const auto fell_line = [](std::vector<MomentFacts> m) {
    add_quest_steps(m, invented_lines);
    for (const MomentFacts& x : m) {
      if (x.kind == K::Fell) return x.line;
    }
    return std::string("no fell step");
  };
  MomentFacts died = moment(K::Fell, 10, "ferry_warden", "duel", false);
  CHECK(fell_line({died}) == "The warden fell in the duel.");
  MomentFacts after = moment(K::Changed, 10, "ferry_warden", "dead", false);
  after.from = "duel";
  died.stage = "dead";
  died.pt = after.pt + kFellWindowMs;  // the stage moved on the death, read a moment before the dead bit
  CHECK(fell_line({after, died}) == "The warden fell in the duel.");
  died.pt = after.pt + kFellWindowMs + 1;  // too long after: another moment
  CHECK(fell_line({after, died}).empty());
  died.stage = "behind_bars";  // a stage with no fell line
  died.pt = after.pt;
  CHECK(fell_line({after, died}).empty());
}

TEST_CASE("memory pages: the journey graph draws a chain for each person met and two of the foes fought") {
  const json g = MemoryPages::body("journey.graph/1", world());
  REQUIRE(g.contains("nodes"));
  std::vector<std::string> ids;
  for (const json& n : g["nodes"]) ids.push_back(n["id"].get<std::string>());
  // The people met, by name, then the moments in the order of play, then the foes; the death of someone never met is
  // not drawn.
  CHECK(ids == std::vector<std::string>{"p/ferry_warden", "p/lantern_keeper", "e/102", "e/105", "f/tower_sentinel",
                                        "f/b7100"});
  // The chains in the order of their first step: each person's from their first meeting, the great foes' from the first
  // faced, the other foes' from the first felled (S14.3.f). A chain's and its head's details are the person's card in
  // the step family; the foes' chains take the boss kind.
  CHECK(g["chains"] == json::array({json{{"id", "c/lantern_keeper"}, {"kind", "person"},
                                         {"title", "Oswin the Lamplighter"}, {"detail", "1.p.lantern_keeper"}},
                                    json{{"id", "c/ferry_warden"}, {"kind", "person"}, {"title", "Merrit of the Ferry"},
                                         {"detail", "1.p.ferry_warden"}},
                                    json{{"id", "c/foes"}, {"kind", "boss"}, {"title", "Great foes"}},
                                    json{{"id", "c/others"}, {"kind", "boss"}, {"title", "Other foes felled"}}}));
  CHECK(g["nodes"][0] == json{{"id", "p/ferry_warden"}, {"kind", "person"}, {"label", "Merrit of the Ferry"},
                              {"t", 3000}, {"chain", "c/ferry_warden"}, {"detail", "1.p.ferry_warden"},
                              {"tip", "Met once"}});
  CHECK(g["nodes"][2] == json{{"id", "e/102"}, {"t", 4000}, {"chain", "c/ferry_warden"}, {"detail", "1.e.102"},
                              {"kind", "beside"}, {"label", "Fought beside Merrit of the Ferry"}});
  CHECK(g["nodes"][3] == json{{"id", "e/105"}, {"t", 8900}, {"chain", "c/lantern_keeper"}, {"detail", "1.e.105"},
                              {"image", "j1.s105"}, {"kind", "talk"}, {"label", "A talk with Oswin the Lamplighter"},
                              {"tip", "6 lines"}});
  // A great foe: at its first facing, with Lore's title, felled, so of the boss kind, with the picture of its fall; and
  // another foe felled, at its fall, in plain words while the game's names are not read (S14.3.a).
  CHECK(g["nodes"][4] == json{{"id", "f/tower_sentinel"}, {"t", 3900}, {"chain", "c/foes"}, {"kind", "boss"},
                              {"label", "A sentinel at the old tower"}, {"tip", "Faced once before it fell"},
                              {"detail", "1.f.tower_sentinel"}, {"image", "j1.s103"}});
  CHECK(g["nodes"][5] == json{{"id", "f/b7100"}, {"t", 9500}, {"chain", "c/others"}, {"kind", "boss"},
                              {"label", "A foe felled"}, {"tip", "Felled at the first try"}, {"detail", "1.f.b7100"}});
  // The one link between chains: the fight beside the warden to the foe fought in it. No thread, no person's links.
  CHECK(g["links"] == json::array({json{{"from", "e/102"}, {"to", "f/tower_sentinel"}, {"kind", "with"}}}));
  CHECK(g.dump().find("unmet_stranger") == std::string::npos);
  // The second journey's: its one person met, the fight beside them, and the great foe faced, still standing.
  const json second = MemoryPages::body("journey.graph/2", world());
  CHECK(second["nodes"].size() == 3);
  CHECK(second["nodes"][2] == json{{"id", "f/tower_sentinel"}, {"t", 695}, {"chain", "c/foes"}, {"kind", "foe"},
                                   {"label", "A sentinel at the old tower"}, {"tip", "Faced once"},
                                   {"detail", "2.f.tower_sentinel"}});
  CHECK(second["links"] == json::array());
  REQUIRE(second["chains"].size() == 2);  // no other foe felled: no others' chain
  CHECK(second["chains"][0]["id"] == "c/foes");  // faced before the person was met
  // Moments not read yet: nothing is published, as with a journey not held.
  MemoryFacts unread = *world();
  unread.journeys[1].moments_read = false;
  CHECK(MemoryPages::body("journey.graph/2", &unread) == json::object());
  CHECK(MemoryPages::body("journey.graph/9", world()) == json::object());
  CHECK(MemoryPages::body("journey.graph/1", nullptr) == json::object());
  CHECK(MemoryPages::owns("journey.graph/1"));
}

namespace {

// A journey of one person met, with moments of one kind at the given play times (ms), its moments read: fights beside
// them by default, which are never folded, so that each moment is a node.
MemoryFacts moments_at(const std::vector<std::uint64_t>& times, std::string name = "Oswin the Lamplighter",
                       MomentFacts::Kind kind = MomentFacts::Kind::Beside) {
  MemoryFacts f;
  f.loaded = true;
  JourneyFacts j;
  j.journey = 1;
  j.current = true;
  j.moments_read = true;
  MemberFacts m;
  m.persona = "lantern_keeper";
  m.name = std::move(name);
  m.met = 3;
  j.members = {m};
  std::uint64_t id = 0;
  for (const std::uint64_t t : times) {
    j.moments.push_back(MomentFacts{kind, ++id, t, "lantern_keeper", 12, 0, false});
  }
  f.journeys = {j};
  return f;
}

TEST_CASE("memory pages: a person whose card key would not fit a member of the step family opens no details") {
  // "journey.step/" and the key within a topic's 64 bytes: journey 1's key "1.p.<persona>" fits for 47 characters.
  for (const std::size_t size : {std::size_t{47}, std::size_t{48}}) {
    MemoryFacts f = moments_at({1000});
    const std::string persona(size, 'k');
    f.journeys[0].members[0].persona = persona;
    f.journeys[0].moments[0].persona = persona;
    const json g = MemoryPages::body("journey.graph/1", &f);
    REQUIRE(g["chains"].size() == 1);
    const json* person = nullptr;
    for (const json& n : g["nodes"]) {
      if (n["id"] == "p/" + persona) person = &n;
    }
    REQUIRE(person != nullptr);
    CHECK((*person)["chain"] == "c/" + persona);  // still drawn on its chain
    CHECK(person->contains("detail") == (size == 47));
    CHECK(g["chains"][0].contains("detail") == (size == 47));
    if (size == 47) CHECK(("journey.step/" + (*person)["detail"].get<std::string>()).size() == 64);
  }
}

std::vector<std::string> ids_of(const json& body) {
  std::vector<std::string> out;
  for (const json& n : body["nodes"]) out.push_back(n["id"].get<std::string>());
  return out;
}

}  // namespace

TEST_CASE("memory pages: a long journey's graph comes in parts, each closed stretch's runs, the newest in the topic") {
  // Moments in three stretches of ten hours: 600 in the first, 3 in the second, 2 in the third, which is still open.
  std::vector<std::uint64_t> times;
  for (std::uint64_t i = 0; i < 600; ++i) times.push_back(1000 + i * 1000);
  for (const std::uint64_t t : {kGraphStretchMs + 5000, kGraphStretchMs + 6000, kGraphStretchMs + 7000,
                                2 * kGraphStretchMs + 1000, 2 * kGraphStretchMs + 2000}) {
    times.push_back(t);
  }
  const MemoryFacts f = moments_at(times);
  const json g = MemoryPages::body("journey.graph/1", &f);
  CHECK(g["parts"] == json::array({"1.0.0", "1.0.1", "1.1.0"}));
  CHECK(ids_of(g) == std::vector<std::string>{"p/lantern_keeper", "e/604", "e/605"});  // the people and the newest
  CHECK(g["chains"].size() == 1);  // the chains ride in the topic alone
  CHECK(g["links"] == json::array());
  const json first = MemoryPages::body("journey.graph_part/1.0.0", &f);
  REQUIRE(first["nodes"].size() == kGraphPartMoments);
  CHECK(first["nodes"][0]["id"] == "e/1");
  CHECK(first["nodes"][0]["chain"] == "c/lantern_keeper");
  CHECK(first["links"] == json::array());
  CHECK_FALSE(first.contains("parts"));
  CHECK_FALSE(first.contains("chains"));
  const json second = MemoryPages::body("journey.graph_part/1.0.1", &f);
  CHECK(second["nodes"].size() == 100);
  CHECK(MemoryPages::body("journey.graph_part/1.1.0", &f)["nodes"].size() == 3);
  CHECK(MemoryPages::body("journey.graph_part/1.2.0", &f) == json::object());  // the open stretch is no part
  CHECK(MemoryPages::body("journey.graph_part/2.0.0", &f) == json::object());  // a journey not held
  CHECK(MemoryPages::owns("journey.graph_part/1.0.0"));
  // A closed stretch's parts do not change when a moment is added.
  std::vector<std::uint64_t> more = times;
  more.push_back(2 * kGraphStretchMs + 3000);
  const MemoryFacts after = moments_at(more);
  CHECK(MemoryPages::body("journey.graph_part/1.0.0", &after) == first);
  CHECK(MemoryPages::body("journey.graph_part/1.1.0", &after) == MemoryPages::body("journey.graph_part/1.1.0", &f));
}

TEST_CASE("memory pages: the journey graph keeps within GraceUI's limits, the newest moments kept") {
  // 6,000 moments in one stretch, with a name longer than a label: 4,096 nodes across the bodies, each body within
  // 256 KiB with every step's picture named, the labels cut to 64 characters with an ellipsis last.
  std::vector<std::uint64_t> times;
  for (std::uint64_t i = 1; i <= 6000; ++i) times.push_back(i * 1000);
  MemoryFacts f = moments_at(times, std::string(80, 'n'));
  for (MomentFacts& m : f.journeys[0].moments) m.pictured = true;  // and every step with its picture
  const json g = MemoryPages::body("journey.graph/1", &f);
  REQUIRE(g.contains("parts"));
  std::size_t nodes = g["nodes"].size();
  CHECK(g.dump().size() <= kGraphBytes);
  for (const json& key : g["parts"]) {
    const json part = MemoryPages::body("journey.graph_part/" + key.get<std::string>(), &f);
    CHECK(part.dump().size() <= kGraphBytes);
    nodes += part["nodes"].size();
  }
  CHECK(nodes == kGraphNodes);
  CHECK(g["parts"].size() == 8);
  CHECK(g["nodes"][0]["label"] == std::string(63, 'n') + "…");
  CHECK(g["nodes"].back()["id"] == "e/6000");  // the newest kept
  CHECK(g["nodes"].back()["image"] == "j1.s6000");
  CHECK(MemoryPages::body("journey.graph_part/1.0.0", &f)["nodes"][0]["id"] == "e/1906");  // the oldest left out
  // At most 64 parts: one moment in each of 70 stretches leaves the oldest five out.
  std::vector<std::uint64_t> sparse;
  for (std::uint64_t s = 0; s < 70; ++s) sparse.push_back(s * kGraphStretchMs + 1000);
  const MemoryFacts wide = moments_at(sparse);
  const json w = MemoryPages::body("journey.graph/1", &wide);
  CHECK(w["parts"].size() == kGraphParts);
  CHECK(w["parts"][0] == "1.5.0");
  CHECK(ids_of(w) == std::vector<std::string>{"p/lantern_keeper", "e/70"});
  const json oldest = MemoryPages::body("journey.graph_part/1.5.0", &wide);
  CHECK(ids_of(oldest) == std::vector<std::string>{"e/6"});
}

TEST_CASE("memory pages: a run of talks with one person is one step, named by its first talk, within its piece") {
  // Four talks, then a fight beside, then two talks, all in the open stretch: three steps in the person's chain.
  MemoryFacts f = moments_at({1000, 2000, 3000, 4000, 5000, 6000, 7000}, "Oswin the Lamplighter",
                             MomentFacts::Kind::Talk);
  f.journeys[0].moments[4].kind = MomentFacts::Kind::Beside;
  // Another person's talk between the last two does not end the run: the order is the chain's.
  MemberFacts other;
  other.persona = "ferry_warden";
  other.name = "Merrit of the Ferry";
  other.met = 1;
  f.journeys[0].members.push_back(other);
  f.journeys[0].moments.insert(f.journeys[0].moments.begin() + 6,
                               MomentFacts{MomentFacts::Kind::Talk, 50, 6500, "ferry_warden", 3, 0, false});
  const json g = MemoryPages::body("journey.graph/1", &f);
  CHECK(ids_of(g) == std::vector<std::string>{"p/lantern_keeper", "p/ferry_warden", "e/1", "e/5", "e/6", "e/50"});
  CHECK(g["nodes"][2] == json{{"id", "e/1"}, {"t", 1}, {"chain", "c/lantern_keeper"}, {"detail", "1.e.1"},
                              {"kind", "talk"}, {"label", "Talks with Oswin the Lamplighter"}, {"tip", "4 talks"}});
  CHECK(g["nodes"][4]["tip"] == "2 talks");
  CHECK(g["nodes"][5] == json{{"id", "e/50"}, {"t", 6}, {"chain", "c/ferry_warden"}, {"detail", "1.e.50"},
                              {"kind", "talk"}, {"label", "A talk with Merrit of the Ferry"}, {"tip", "3 lines"}});
  // A run is never folded across pieces: 600 talks in a closed stretch are two steps, one in each of its parts, and the
  // open stretch's two talks a third, in the topic.
  std::vector<std::uint64_t> times;
  for (std::uint64_t i = 0; i < 600; ++i) times.push_back(1000 + i * 1000);
  times.push_back(kGraphStretchMs + 1000);
  times.push_back(kGraphStretchMs + 2000);
  const MemoryFacts long_run = moments_at(times, "Oswin the Lamplighter", MomentFacts::Kind::Talk);
  const json topic = MemoryPages::body("journey.graph/1", &long_run);
  CHECK(topic["parts"] == json::array({"1.0.0", "1.0.1"}));
  CHECK(ids_of(topic) == std::vector<std::string>{"p/lantern_keeper", "e/601"});
  CHECK(topic["nodes"][1]["tip"] == "2 talks");
  const json part = MemoryPages::body("journey.graph_part/1.0.0", &long_run);
  CHECK(ids_of(part) == std::vector<std::string>{"e/1"});
  CHECK(part["nodes"][0]["tip"] == "500 talks");
  CHECK(MemoryPages::body("journey.graph_part/1.0.1", &long_run)["nodes"][0]["tip"] == "100 talks");
}

TEST_CASE("memory pages: a step names the picture of its first moment that has one, keyed as it was captured") {
  // Four talks folded into one step, the first without a picture (its capture ended otherwise) and the second and
  // third with one; a fight beside with none; a fight beside in another journey with one.
  MemoryFacts f = moments_at({1000, 2000, 3000, 4000, 5000}, "Oswin the Lamplighter", MomentFacts::Kind::Talk);
  f.journeys[0].moments[4].kind = MomentFacts::Kind::Beside;
  f.journeys[0].moments[1].pictured = true;
  f.journeys[0].moments[2].pictured = true;
  const json g = MemoryPages::body("journey.graph/1", &f);
  REQUIRE(ids_of(g) == std::vector<std::string>{"p/lantern_keeper", "e/1", "e/5"});
  CHECK(g["nodes"][1]["image"] == "j1.s2");
  CHECK_FALSE(g["nodes"][2].contains("image"));  // not captured, or not ok: its body
  CHECK_FALSE(g["nodes"][0].contains("image"));  // a person's node wears none
  // The step's card is the same with or without its picture.
  f.journeys[0].moments[1].pictured = false;
  f.journeys[0].moments[2].pictured = false;
  const json bare = MemoryPages::body("journey.step/1.e.1", &f);
  f.journeys[0].moments[1].pictured = true;
  CHECK(MemoryPages::body("journey.step/1.e.1", &f) == bare);
  // Another journey's key names its own journey.
  MemoryFacts other = moments_at({1000});
  other.journeys[0].journey = 3;
  other.journeys[0].moments[0].pictured = true;
  CHECK(MemoryPages::body("journey.graph/3", &other)["nodes"][1]["image"] == "j3.s1");
}

TEST_CASE("memory pages: a step's details: a person's card, a step's card, its talks, transcripts and memories") {
  CHECK(MemoryPages::owns("journey.step/1.e.105"));
  // A person's card, their state and their meetings each on a line; nobody not met on the journey.
  const json card = MemoryPages::body("journey.step/1.p.ferry_warden", world());
  REQUIRE(card["card"]["items"].size() >= 2);
  CHECK(card["card"]["items"][0]["label"] == "Status");
  CHECK(card["card"]["items"][1]["label"] == "Met");  // the meetings in one row
  CHECK(MemoryPages::body("journey.step/2.p.ferry_warden", world()) == json::object());
  // A step that is no talk: its card alone.
  CHECK(MemoryPages::body("journey.step/1.e.102", world()) ==
        json{{"card", json{{"items", json::array({json{{"label", "What"}, {"value", "Fought beside Merrit of the Ferry"}},
                                                  json{{"label", "When"}, {"value", "After 1 h 06 of play"}}})}}}});
  // A foe's step (S14.3.f): a great foe's card, with Lore's lines, its first facing, its fall and its count; another
  // foe's, its fall and its count; a foe not fought on the journey, nothing.
  CHECK(MemoryPages::body("journey.step/1.f.tower_sentinel", world()) ==
        json{{"card", json{{"items", json::array({
                              json{{"label", "What"}, {"value", "A sentinel at the old tower"}},
                              json{{"label", "First faced"}, {"value", "After 1 h 05 of play"}},
                              json{{"label", "What happened"},
                                   {"value", "It stood at the tower's door and would not let you pass."}},
                              json{{"label", "Felled"}, {"value", "After 1 h 08 of play"}},
                              json{{"label", "Of note"}, {"value", "Faced once before it fell"}},
                              json{{"label", "At its fall"}, {"value", "The tower's door stands open now."}}})}}}});
  CHECK(MemoryPages::body("journey.step/1.f.b7100", world()) ==
        json{{"card", json{{"items", json::array({json{{"label", "What"}, {"value", "A foe felled"}},
                                                  json{{"label", "Felled"}, {"value", "After 2 h 38 of play"}},
                                                  json{{"label", "Of note"}, {"value", "Felled at the first try"}}})}}}});
  // With the name the game's bar gave it, in both; a great foe keeps Lore's title whatever its bar says.
  MemoryFacts named = *world();
  for (JourneyFacts& j : named.journeys) {
    for (FoeFacts& e : j.foes) e.name = "Gate Warden";
  }
  CHECK(MemoryPages::body("journey.step/1.f.b7100", &named)["card"]["items"][0]["value"] == "Gate Warden");
  CHECK(MemoryPages::body("journey.step/1.f.tower_sentinel", &named)["card"]["items"][0]["value"] ==
        "A sentinel at the old tower");
  CHECK(MemoryPages::body("journey.graph/1", &named)["nodes"][5]["label"] == "Gate Warden");
  const json standing = MemoryPages::body("journey.step/2.f.tower_sentinel", world());
  REQUIRE(standing["card"]["items"].size() == 4);  // no fall: no Felled and no line at its fall
  CHECK(standing["card"]["items"][3] == json{{"label", "Of note"}, {"value", "Faced once"}});
  CHECK(MemoryPages::body("journey.step/2.f.b7100", world()) == json::object());
  CHECK(MemoryPages::body("journey.step/1.f.Tower", world()) == json::object());  // not a word
  // A talk before its transcript is read: its card, its one talk, and the memory kept from its conversation.
  MemoryFacts f = *world();
  const json talk = MemoryPages::body("journey.step/1.e.105", &f);
  CHECK(talk["card"]["items"][2] == json{{"label", "Of note"}, {"value", "6 lines"}});
  CHECK(talk["talks"]["rows"] == json::array({json{{"id", "105"}, {"when", "2 h 28"}, {"lines", "6"}}}));
  CHECK_FALSE(talk.contains("transcript"));
  REQUIRE(talk.contains("memories"));
  CHECK(talk["memories"]["rows"][0]["keepsake"] == "They asked whose lamp it was.");
  // Opening it asks for its transcript, once; read, the lines are shown as they were.
  MemoryPages pages;
  pages.want({"journey.step/1.e.105"}, &f);
  pages.want({"journey.step/1.e.105"}, &f);
  CHECK(pages.take_requests() ==
        std::vector<MemoryRequest>{MemoryRequest{MemoryRequest::Kind::Transcript, 1, {}, 7}});
  f.transcripts[7] = {LineFacts{true, "", "Whose lamp is this?", 8800000},
                      LineFacts{false, "Oswin the Lamplighter", "Mine, while it burns.", 8810000}};
  const json read = MemoryPages::body("journey.step/1.e.105", &f);
  REQUIRE(read.contains("transcript"));
  CHECK(read["transcript"]["rows"][0] ==
        json{{"id", "7.1"}, {"who", "You"}, {"line", "Whose lamp is this?"}, {"when", "2 h 26"}});
  CHECK(read["transcript"]["rows"][1]["who"] == "Oswin the Lamplighter");
  // No such step, a talk folded into an earlier one, another journey's, and keys of no step: nothing.
  CHECK(MemoryPages::body("journey.step/1.e.999", &f) == json::object());
  CHECK(MemoryPages::body("journey.step/1.e.104", &f) == json::object());  // the unmet stranger's death: not drawn
  CHECK(MemoryPages::body("journey.step/9.e.105", &f) == json::object());
  for (const char* bad : {"journey.step/1.x.105", "journey.step/1.e.", "journey.step/1.p.Bad Name", "journey.step/0.e.1",
                          "journey.step/1e105"}) {
    CHECK(MemoryPages::body(bad, &f) == json::object());
  }
  // A folded run: its card spans its talks; only the newest kStepTalks transcripts are asked and shown.
  std::vector<std::uint64_t> times;
  for (std::uint64_t i = 1; i <= kStepTalks + 2; ++i) times.push_back(i * 60000);
  MemoryFacts run = moments_at(times, "Oswin the Lamplighter", MomentFacts::Kind::Talk);
  for (MomentFacts& m : run.journeys[0].moments) m.conv = 100 + m.id;
  const json folded = MemoryPages::body("journey.step/1.e.1", &run);
  CHECK(folded["card"]["items"][1] == json{{"label", "When"}, {"value", "From 1 min to 12 min of play"}});
  CHECK(folded["talks"]["rows"].size() == kStepTalks + 2);
  CHECK(MemoryPages::body("journey.step/1.e.2", &run) == json::object());  // folded into the first
  MemoryPages more;
  more.want({"journey.step/1.e.1"}, &run);
  const std::vector<MemoryRequest> asked = more.take_requests();
  REQUIRE(asked.size() == kStepTalks);
  CHECK(asked.front().conv == 103);  // the two oldest left out
  CHECK(asked.back().conv == 100 + kStepTalks + 2);
}

TEST_CASE("memory pages: watching a journey's graph asks the DLL for its moments, once while the file is open") {
  MemoryPages pages;
  pages.want({"journey.graph/1", "journey.graph/9", "journey.graph/x"}, world());
  CHECK(pages.take_requests() ==
        std::vector<MemoryRequest>{MemoryRequest{MemoryRequest::Kind::Graph, 1, {}, 0}});  // a journey held alone
  pages.want({"journey.graph/1"}, world());
  CHECK(pages.take_requests().empty());
  pages.want({}, nullptr);  // the file closed
  pages.want({"journey.graph/1"}, world());
  CHECK(pages.take_requests().size() == 1);
}

TEST_CASE("memory pages: a quest step is a step of its own in its person's chain, its line on a click") {
  MemoryFacts f = moments_at({});
  f.journeys[0].moments = stage_moments();
  add_quest_steps(f.journeys[0].moments, invented_lines);
  const json g = MemoryPages::body("journey.graph/1", &f);
  // The base stage's line is no step (WHY§1123); the door's step ends the run of talks, and the door's talks start
  // their own.
  REQUIRE(ids_of(g) == std::vector<std::string>{"p/lantern_keeper", "e/2", "q/4", "e/4", "e/5", "e/6"});
  CHECK(g["nodes"][2] == json{{"id", "q/4"}, {"t", 240}, {"chain", "c/lantern_keeper"}, {"detail", "1.q.4"},
                              {"image", "j1.s4"}, {"kind", "quest"}, {"label", "The shut door"}});
  CHECK_FALSE(g["nodes"][3].contains("image"));
  CHECK(g["nodes"][1]["tip"] == "2 talks");  // talks 2 and 3, at the base stage and the door's first, unmet
  CHECK(g["nodes"][5]["tip"] == "2 talks");  // talks 6 and 8: a stage with no title adds no step to end the run
  // The base stage's line is the first meeting's, in the details of the chain's head.
  const json head = MemoryPages::body("journey.step/1.p.lantern_keeper", &f);
  CHECK(head["card"]["items"].back() == json{{"label", "First meeting"}, {"value", "They met by a lamp."}});
  CHECK(MemoryPages::body("journey.step/1.q.1", &f) == json::object());
  // Its details: its card with its line for the player.
  CHECK(MemoryPages::body("journey.step/1.q.4", &f) ==
        json{{"card", json{{"items", json::array({json{{"label", "What"}, {"value", "The shut door"}},
                                                  json{{"label", "When"}, {"value", "After 4 min of play"}},
                                                  json{{"label", "What happened"},
                                                       {"value", "The lamplighter found it shut."}}})}}}});
  // The talk at the same event is its own step, by its own key; a quest key of no quest step names nothing.
  CHECK(MemoryPages::body("journey.step/1.e.4", &f).contains("talks"));
  CHECK(MemoryPages::body("journey.step/1.q.2", &f) == json::object());
  CHECK(MemoryPages::body("journey.step/1.q.", &f) == json::object());
  // Never met at the base stage: no first meeting's line.
  MemoryFacts later = moments_at({});
  later.journeys[0].moments = {moment(K::Talk, 4, "lantern_keeper", "door", true)};
  add_quest_steps(later.journeys[0].moments, invented_lines);
  const json late = MemoryPages::body("journey.step/1.p.lantern_keeper", &later);
  CHECK(late.dump().find("First meeting") == std::string::npos);
  // A native talk added by hand, never through add_quest_steps, is never drawn.
  MemoryFacts raw = moments_at({});
  raw.journeys[0].moments = {moment(K::Native, 1, "lantern_keeper", "base", true)};
  CHECK(ids_of(MemoryPages::body("journey.graph/1", &raw)) == std::vector<std::string>{"p/lantern_keeper"});
}
