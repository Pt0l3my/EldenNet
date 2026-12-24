// The units open for an NPC at a state (knowledge.hpp open_units; proposal 0006 §4.3, §5): the unlock tables of
// tests/knowledge/unlock.toml, written by hand, compared exactly for each fixture NPC at each of the nine fixture
// states; the proposal's two walk-throughs on invented stand-ins; unverified leads; and the links' own rules.
#include <doctest.h>

#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <toml.hpp>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::array<const char*, 9> kStates = {"fresh",        "after_godrick", "two_runes",  "after_radahn", "after_rykard",
                                                "after_morgott", "after_mohg",    "erdtree_burned", "ashen"};
constexpr std::array<const char*, 2> kNpcs = {"test_tollwarden", "test_stake"};

// A unit as the table writes it.
std::string row(const OpenUnit& u) {
  const std::string how = u.version < 0 ? "text" : "v" + std::to_string(u.version);
  const std::string spoiler = " s" + std::to_string(u.spoiler);
  if (u.block == UnitBlock::Self) return "self - - " + how + spoiler;
  if (u.block == UnitBlock::News) return std::string("news - ") + (u.certainty ? to_string(*u.certainty) : "-") + " " + how + spoiler;
  return std::string(to_string(u.block)) + " " + to_string(u.mode) + " " + (u.certainty ? to_string(*u.certainty) : "-") + " " + how +
         spoiler;
}

std::vector<OpenUnit> open_at(const UnitsWorld& w, const std::string& npc, const FlagState& fs) {
  return w.knowledge.open_units(units_subject(w, npc), fs, w.knowledge.derive(fs));
}

const OpenUnit* find(const std::vector<OpenUnit>& units, std::string_view id) {
  for (const OpenUnit& u : units) {
    if (u.id == id) return &u;
  }
  return nullptr;
}

std::vector<std::string> ids(const std::vector<OpenUnit>& units) {
  std::vector<std::string> out;
  for (const OpenUnit& u : units) out.push_back(u.id);
  return out;
}

}  // namespace

TEST_CASE("a character knows by name whom an open unit names, and nobody by a unit that is shut") {
  const auto known = [](const std::string& of_entry) {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      const std::string_view about = "about   = \"test_stake\"", when = "when    = [\"true\"]";
      for (ContentFile& f : files) {
        if (f.path != "knowledge/lore/figures/strangers.toml") continue;
        f.text.replace(f.text.find(about), about.size(), "about   = \"test_stake\"\ncalled  = \"stranger\"");
        f.text.replace(f.text.find(when), when.size(), of_entry);
      }
    });
    const FlagState fs = units_state(w, "fresh");
    return w.knowledge.names_known(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs));
  };
  CHECK(known("when    = [\"true\"]") == std::vector<Call>{Call{"test_stake", "stranger"}});
  CHECK(known("when    = [\"runes >= 2\"]").empty());
}

TEST_CASE("K3: the open units equal tests/knowledge/unlock.toml for each fixture NPC at each fixture state") {
  const UnitsWorld w = units_world();
  const std::string_view text = test_file("tests/knowledge/unlock.toml");
  REQUIRE_FALSE(text.empty());
  const toml::parse_result table = toml::parse(text);
  REQUIRE(table);
  std::size_t rows = 0;
  for (const char* state : kStates) {
    const FlagState fs = units_state(w, state);
    for (const char* npc : kNpcs) {
      CAPTURE(state);
      CAPTURE(npc);
      const toml::table* expect = table[state][npc].as_table();
      REQUIRE(expect != nullptr);
      const std::vector<OpenUnit> open = open_at(w, npc, fs);
      // Every unit the table lists: shut, or open as written.
      std::set<std::string> listed;
      for (auto&& [key, value] : *expect) {
        const std::string id(key.str());
        CAPTURE(id);
        listed.insert(id);
        const OpenUnit* u = find(open, id);
        CHECK((u != nullptr ? row(*u) : std::string("shut")) == value.value_or(std::string()));
        ++rows;
      }
      // And nothing open that the table does not list.
      for (const OpenUnit& u : open) CHECK_MESSAGE(listed.contains(u.id), u.id);
      // An id is given once.
      const std::vector<std::string> given = ids(open);
      CHECK(std::set<std::string>(given.begin(), given.end()).size() == open.size());
    }
  }
  CHECK(rows == 9 * (15 + 8));
}

TEST_CASE("K3: KN7's reading gives the self and always units the full reading gives, for every NPC (WHY§1242)") {
  const UnitsWorld w = units_world();
  // What KN7 counts, in order: the self units, and the known units of mode always.
  const auto counted = [](const std::vector<OpenUnit>& units) {
    std::vector<std::string> out;
    for (const OpenUnit& u : units) {
      if (u.block == UnitBlock::Self || (u.block == UnitBlock::Known && u.mode == UnitMode::Always)) out.push_back(u.id + " " + u.text);
    }
    return out;
  };
  std::size_t compared = 0;
  for (const char* state : kStates) {
    const FlagState fs = units_state(w, state);
    const WorldView view = w.knowledge.derive(fs);
    for (std::size_t s = 0; s < w.knowledge.subjects(); ++s) {
      const std::vector<std::string> all = counted(w.knowledge.open_units(s, fs, view, {}, kRecallFavour));
      const std::vector<std::string> few =
          counted(w.knowledge.open_units(s, fs, view, {}, kRecallFavour, Knowledge::Units::SelfAndAlways));
      CHECK_MESSAGE(all == few, (std::string(w.knowledge.subject_id(s)) + " at " + state));
      compared += all.size();
    }
  }
  CHECK(compared > 100);
}

TEST_CASE("K3: a unit carries its segment's route, the library's topics and the text of the version given") {
  const UnitsWorld w = units_world();
  const std::vector<OpenUnit> fresh = open_at(w, "test_tollwarden", units_state(w, "fresh"));
  // In the file's order: each segment's own text and parts, then what it links.
  CHECK(ids(fresh) == std::vector<std::string>{"post", "lore.things.test_bridge.toll_bridge", "lore.things.test_bridge.toll_bridge#watch",
                                               "lore.peoples.tollfolk.wardens#trade", "lore.figures.strangers.waiting_stranger",
                                               "keeper"});
  const OpenUnit* post = find(fresh, "post");
  REQUIRE(post != nullptr);
  CHECK(post->via == "post");
  CHECK(post->mode == UnitMode::Always);
  CHECK(post->priority == 80);
  CHECK_FALSE(post->library);
  CHECK(post->text == "The toll at the bridge is two coins for a traveller and four for a cart.");
  const OpenUnit* watch = find(fresh, "lore.things.test_bridge.toll_bridge#watch");
  REQUIRE(watch != nullptr);
  CHECK(watch->via == "bridge");
  CHECK(watch->library);
  CHECK(watch->mode == UnitMode::Topic);
  CHECK(watch->priority == 50);
  CHECK(watch->topics == std::vector<std::string>{"bridge", "toll", "gully", "watch", "guard"});  // the entry's, then the part's
  CHECK(watch->text == "Men of the castle keep the watch on the bridge.");
  const OpenUnit* stranger = find(fresh, "lore.figures.strangers.waiting_stranger");
  REQUIRE(stranger != nullptr);
  CHECK(stranger->priority == 30);
  CHECK(stranger->certainty == Certainty::Rumour);
  const OpenUnit* keeper = find(fresh, "keeper");
  REQUIRE(keeper != nullptr);
  CHECK(keeper->block == UnitBlock::Self);
  CHECK_FALSE(keeper->certainty.has_value());
}

TEST_CASE("K3: one part, three versions: the last that holds is given, and a later one only with its news") {
  // Proposal 0006 §3.3 and §4.5, on the fixture's bridge: the watch part's three versions for the fixture persona.
  const UnitsWorld w = units_world();
  const auto watch_at = [&](const FlagState& fs) {
    const std::vector<OpenUnit> open = open_at(w, "test_stake", fs);
    const OpenUnit* u = find(open, "lore.things.test_bridge.toll_bridge#watch");
    REQUIRE(u != nullptr);
    return *u;
  };
  OpenUnit u = watch_at(units_state(w, "fresh"));
  CHECK(u.version == 0);
  CHECK(u.text == "Men of the castle keep the watch on the bridge.");
  CHECK(u.spoiler == 0);
  u = watch_at(units_state(w, "after_godrick"));
  CHECK(u.version == 1);
  CHECK(u.text == "No one of the castle keeps the bridge's watch any longer.");
  CHECK(u.spoiler == 1);
  // The capital lies in ash; the news reaches the grassland by no path, and the second version stays.
  u = watch_at(units_state(w, "ashen"));
  CHECK(u.version == 1);
  // The castle's fall as an unverified lead: the earlier version stays. Stale, never a leak.
  u = watch_at(unverified(w, units_state(w, "after_godrick"), "boss.godrick"));
  CHECK(u.version == 0);
  // No frame at all: every unit whose chain needs a flag is shut, and what holds at every state is open.
  const std::vector<OpenUnit> none = open_at(w, "test_stake", w.knowledge.unread());
  CHECK(ids(none) == std::vector<std::string>{"road", "lore.things.test_bridge.toll_bridge#watch", "hope"});
  CHECK(find(none, "lore.things.test_bridge.toll_bridge#watch")->version == 0);

  // A persona that has the capital's news is given the third: the same file, with the news as its own.
  const UnitsWorld knowing = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      // The stage shows nothing in the persona file: the knowledge file naming it is what makes it one (M3, point 7).
      if (f.path == "personas/test_stake.toml") f.text += "\n[[stages]]\nid = \"ash_news\"\nwhen = \"world('capital_ashen')\"\n";
      if (f.path == "knowledge/npcs/test_stake.toml") {
        f.text += "\n[[segment]]\nid = \"ash\"\nblock = \"news\"\nby = \"own\"\nwhen = [\"since('ash_news')\"]\n"
                  "news = \"w:capital_ashen\"\nspoiler = 3\n";
      }
    }
  });
  const std::vector<OpenUnit> open = open_at(knowing, "test_stake", units_state(knowing, "ashen"));
  const OpenUnit* third = find(open, "lore.things.test_bridge.toll_bridge#watch");
  REQUIRE(third != nullptr);
  CHECK(third->version == 2);
  CHECK(third->spoiler == 3);
  CHECK(third->text == "Grey ash drifts over the bridge, and no one keeps its watch.");
  // With the ash unverified, that persona keeps the second.
  const std::vector<OpenUnit> lead =
      open_at(knowing, "test_stake", unverified(knowing, units_state(knowing, "ashen"), "boss.maliketh"));
  CHECK(find(lead, "lore.things.test_bridge.toll_bridge#watch")->version == 1);
}

TEST_CASE("K3: a spoiler-2 unit opens by a verified criterion alone, whatever else its list holds") {
  const UnitsWorld w = units_world();
  const FlagState burned = units_state(w, "erdtree_burned");
  const char* id = "lore.history.test_age.burning";  // ["flag('story.erdtree_burned')", "boss('morgott')"], spoiler 2
  CHECK(find(open_at(w, "test_stake", burned), id) != nullptr);
  // One of the two unverified: the other still opens it (O173).
  CHECK(find(open_at(w, "test_stake", unverified(w, burned, "boss.morgott")), id) != nullptr);
  CHECK(find(open_at(w, "test_stake", unverified(w, burned, "story.erdtree_burned")), id) != nullptr);
  // Both unverified: shut.
  const FlagState leads = unverified(w, unverified(w, burned, "boss.morgott"), "story.erdtree_burned");
  CHECK(find(open_at(w, "test_stake", leads), id) == nullptr);
}

TEST_CASE("K3: a stand-in shows in the library unit's place while it is open, and never opens it") {
  const UnitsWorld w = units_world();
  const char* watch = "lore.things.test_bridge.toll_bridge#watch";
  std::vector<OpenUnit> open = open_at(w, "test_tollwarden", units_state(w, "fresh"));
  CHECK(find(open, watch) != nullptr);
  CHECK(find(open, "watch_view") == nullptr);
  open = open_at(w, "test_tollwarden", units_state(w, "after_godrick"));
  CHECK(find(open, watch) == nullptr);
  const OpenUnit* view = find(open, "watch_view");
  REQUIRE(view != nullptr);
  CHECK(view->certainty == Certainty::Belief);
  CHECK(view->text == "The castle's men will be back on the bridge before the season turns.");
  // The entry's other parts are not hidden: the stand-in names one part.
  CHECK(find(open, "lore.things.test_bridge.toll_bridge") != nullptr);
  // The other NPC, with no stand-in, is given the library's unit.
  CHECK(find(open_at(w, "test_stake", units_state(w, "after_godrick")), watch) != nullptr);

  // A stand-in for a whole entry hides every part of it; one for a unit its NPC does not link opens nothing.
  const UnitsWorld whole = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path != "knowledge/npcs/test_tollwarden.toml") continue;
      const std::string from = "over      = [\"lore.things.test_bridge.toll_bridge#watch\"]";
      f.text.replace(f.text.find(from), from.size(), "over      = [\"lore.things.test_bridge.toll_bridge\"]");
    }
  });
  open = open_at(whole, "test_tollwarden", units_state(whole, "two_runes"));
  for (const OpenUnit& u : open) CHECK(u.id.rfind("lore.things.test_bridge.toll_bridge", 0) != 0);
  CHECK(find(open, "watch_view") != nullptr);
}

TEST_CASE("K3: a link sits in a part, and takes the part's criteria too") {
  // The toll-warden's `bridge` segment with its second link moved into a part that opens with the queen's news.
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    for (ContentFile& f : files) {
      if (f.path != "knowledge/npcs/test_tollwarden.toml") continue;
      const std::string from = "link      = [\"lore.things.test_bridge.toll_bridge\", \"lore.peoples.tollfolk.wardens#trade\"]";
      f.text.replace(f.text.find(from), from.size(),
                     "link      = [\"lore.things.test_bridge.toll_bridge\"]\n  [[segment.part]]\n  id = \"folk\"\n"
                     "  when = [\"knows('queen_fallen')\"]\n  spoiler = 1\n  link = [\"lore.peoples.tollfolk.wardens\"]");
    }
  });
  const NpcKnowledge* file = w.knowledge.knowledge_files().npc("test_tollwarden");
  REQUIRE(file != nullptr);
  CHECK(file->linked.size() == 8);  // the bridge's three parts, the wardens' two through the part, and talk's three
  std::vector<OpenUnit> open = open_at(w, "test_tollwarden", units_state(w, "after_godrick"));
  CHECK(find(open, "lore.peoples.tollfolk.wardens#trade") == nullptr);
  open = open_at(w, "test_tollwarden", units_state(w, "two_runes"));
  const OpenUnit* trade = find(open, "lore.peoples.tollfolk.wardens#trade");
  REQUIRE(trade != nullptr);
  CHECK(trade->spoiler == 1);                      // the highest along the chain: the linking part's
  CHECK(trade->certainty == Certainty::Fact);      // the segment's: a personal file's knows() caps nothing
  // The entry's other part needs its own criteria as well: journey 2, or the queen's flag.
  CHECK(find(open, "lore.peoples.tollfolk.wardens#oath") != nullptr);
  CHECK(find(open_at(w, "test_tollwarden", units_state(w, "after_radahn")), "lore.peoples.tollfolk.wardens#oath") == nullptr);
}

TEST_CASE("K3: the links' own rules are refused in fixed words") {
  const std::string warden = "knowledge/npcs/test_tollwarden.toml";
  // The same unit by two links: an entry with every part, and one of its parts again.
  auto errors = units_errors_with(warden, "\"lore.peoples.tollfolk.wardens#trade\"]",
                                  "\"lore.peoples.tollfolk.wardens#trade\", \"lore.things.test_bridge.toll_bridge#watch\"]");
  CHECK_MESSAGE(any_has(errors, "segment[1].link[2]: links a unit of the library this file already links"), joined(errors));
  // An NPC never links the entry that tells of it.
  errors = units_errors_with("knowledge/npcs/test_stake.toml", "link      = [\"lore.history.test_age.burning\"]",
                             "link      = [\"lore.history.test_age.burning\", \"lore.figures.strangers.waiting_stranger\"]");
  CHECK_MESSAGE(any_has(errors, "segment[2].link[1]: an NPC never links the entry that tells of it"), joined(errors));
  // At most 128 units of the library to one NPC (O192). The fixture links a few already: fifteen more entries of
  // eight parts each stay within the cap, and seventeen pass it. A segment links at most sixteen, so the entries go
  // in two segments.
  const auto linking = [&](int entries) {
    std::string library = "schema = 1\n";
    std::array<std::string, 2> links;
    for (int e = 0; e < entries; ++e) {
      const std::string id = "lore.customs.many.e" + std::to_string(e);
      library += "\n[[entry]]\nid = \"" + id + "\"\nwhen = [\"true\"]\nspoiler = 0\ntopics = [\"many\", \"more\"]\n"
                 "drafted = \"hand\"\nreview = \"fixture\"\n";
      for (int p = 0; p < 8; ++p) {
        library += "  [[entry.part]]\n  id = \"p" + std::to_string(p) + "\"\n  text = \"One of many.\"\n";
      }
      std::string& l = links[e < 9 ? 0 : 1];
      l += std::string(l.empty() ? "" : ", ") + "\"" + id + "\"";
    }
    return units_errors([&](std::vector<ContentFile>& files) {
      files.push_back(ContentFile{"knowledge/lore/customs/many.toml", library, ContentOrigin::Shipped});
      for (ContentFile& f : files) {
        if (f.path != "knowledge/npcs/test_stake.toml") continue;
        for (std::size_t i = 0; i < links.size(); ++i) {
          f.text += "\n[[segment]]\nid = \"many" + std::to_string(i) + "\"\nwhen = [\"true\"]\ncertainty = \"rumour\"\nlink = [" +
                    links[i] + "]\n";
        }
      }
    });
  };
  REQUIRE(kLinkedUnitsMax == 128);
  errors = linking(17);
  CHECK_MESSAGE(any_has(errors, "knowledge/npcs/test_stake.toml:0: links more than 128 units of the library"), joined(errors));
  errors = linking(15);
  CHECK_MESSAGE(!any_has(errors, "units of the library"), joined(errors));
}
