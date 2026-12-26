// The deriver (proposal 0009 §2.1 to §2.3): a character whose file has [belongs] is given the library's units by
// what it is and by each entry's audience. The fixtures' library and toll-warden, with audiences and a [belongs]
// laid over them here; invented data throughout.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr const char* kWarden = R"toml(schema = 1
npc    = "test_tollwarden"
drafted = "hand"
review  = "fixture"

[[segment]]
id        = "post"
when      = ["true"]
mode      = "always"
certainty = "fact"
priority  = 80
text      = "The toll at the bridge is two coins for a traveller and four for a cart."

[belongs]
kinds = ["tollkeeper"]

[[belongs.tie]]
to   = "lore.things.test_bridge.toll_bridge"
as   = "keeper"
when = ["knows('castle_fallen')"]
)toml";

void swap_text(std::vector<ContentFile>& files, const std::string& path, const std::string& from, const std::string& to) {
  for (ContentFile& f : files) {
    if (f.path != path) continue;
    const auto at = f.text.find(from);
    REQUIRE_MESSAGE(at != std::string::npos, from);
    f.text.replace(at, from.size(), to);
    return;
  }
  FAIL(path);
}

// Audiences on the fixtures' entries, a kind and a neighbour of the fixtures' added to the shipped audience file, and
// the toll-warden's file with a [belongs].
void derived(std::vector<ContentFile>& files, const std::string& warden = kWarden) {
  swap_text(files, "knowledge/audience.toml", "kinds  = [", "kinds  = [\"tollkeeper\", ");
  for (ContentFile& f : files) {
    if (f.path == "knowledge/audience.toml") f.text += "\n[[near]]\nregion = \"snowfield\"\nto     = [\"limgrave\"]\n";
  }
  const auto audience = [&](const std::string& path, const std::string& id_line, const std::string& value) {
    swap_text(files, path, id_line + "\n", id_line + "\n" + value + "\n");
  };
  audience("knowledge/lore/things/test_bridge.toml", "id      = \"lore.things.test_bridge.toll_bridge\"",
           "audience = [\"kind:tollkeeper\"]");
  audience("knowledge/lore/things/test_bridge.toml", "id      = \"lore.things.test_bridge.gully_ford\"",
           "audience = [\"home:limgrave~rumour\"]");
  audience("knowledge/lore/peoples/tollfolk.toml", "id      = \"lore.peoples.tollfolk.wardens\"", "audience = [\"heard\"]");
  audience("knowledge/lore/peoples/tollfolk.toml", "  id      = \"oath\"",
           "  audience = [\"tie:lore.things.test_bridge.toll_bridge/keeper\"]");
  audience("knowledge/lore/history/test_age.toml", "id      = \"lore.history.test_age.burning\"", "audience = [\"all\"]");
  for (ContentFile& f : files) {
    if (f.path == "knowledge/npcs/test_tollwarden.toml") f.text = warden;
  }
}

const NpcKnowledge& warden_file(const UnitsWorld& w) {
  const NpcKnowledge* n = w.knowledge.knowledge_files().npc("test_tollwarden");
  REQUIRE(n != nullptr);
  return *n;
}

// "<certainty> <entry>#<part>" for each unit the file is given, sorted: the fixtures' own entries, or with `shipped`
// the shipped library's beside them (the fixtures' world holds both).
std::vector<std::string> given(const UnitsWorld& w, bool shipped = false) {
  const NpcKnowledge& n = warden_file(w);
  std::vector<std::string> out;
  for (const LinkedUnit& u : n.linked) {
    const LoreEntry& e = w.knowledge.knowledge_files().entries[u.entry];
    const Segment& s = n.segments[u.segment];
    const bool fixture = e.file.find("test_") != std::string::npos || e.file.find("tollfolk") != std::string::npos ||
                         e.file.find("snowfield") != std::string::npos || e.file.find("strangers") != std::string::npos;
    if (fixture == shipped) continue;
    out.push_back(std::string(to_string(*s.certainty)) + " " + e.id.substr(5) + "#" + e.parts[u.lore_part].id);
  }
  std::sort(out.begin(), out.end());
  return out;
}

const OpenUnit* find(const std::vector<OpenUnit>& units, std::string_view id) {
  const auto it = std::find_if(units.begin(), units.end(), [&](const OpenUnit& u) { return u.id == id; });
  return it == units.end() ? nullptr : &*it;
}

std::vector<OpenUnit> open_at(const UnitsWorld& w, const std::string& state) {
  const FlagState fs = units_state(w, state);
  return w.knowledge.open_units(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs));
}

}  // namespace

TEST_CASE("0009: a character with [belongs] is given the library by what it is") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) { derived(files); });
  // The bridge by his kind; his people's oath by his tie; the rest of his people as everyone hears it; the age's
  // burning as everyone knows it; the ford as his home's rumour; the snowfield's drift as a neighbour's rumour. The
  // stranger's entry names no audience, so no rule gives it.
  CHECK(joined(given(w)) == joined(std::vector<std::string>{
                        "fact history.test_age.burning#base",
                        "fact peoples.tollfolk.wardens#oath",
                        "fact things.test_bridge.toll_bridge#base",
                        "fact things.test_bridge.toll_bridge#repairs",
                        "fact things.test_bridge.toll_bridge#watch",
                        "rumour peoples.tollfolk.wardens#trade",
                        "rumour places.snowfield.test_drift#base",
                        "rumour things.test_bridge.gully_ford#base",
                    }));
  // The shipped library reaches him by the same rules: at home on the grassland, its ground is his as fact; a
  // neighbouring region's is rumour; what everyone knows is his; a far region's ground, with no audience, is not.
  const std::vector<std::string> land = given(w, true);
  const auto holds = [&](std::string_view unit) { return std::find(land.begin(), land.end(), unit) != land.end(); };
  CHECK(holds("fact places.limgrave.roads#base"));
  CHECK(holds("rumour places.stormhill.hill#base"));
  CHECK(holds("fact history.shattering.war#base"));
  CHECK(std::none_of(land.begin(), land.end(), [](const std::string& s) { return s.find(" places.altus.") != std::string::npos; }));
  // Three made segments beside his own: fact, rumour, and fact behind the tie's criteria.
  const NpcKnowledge& n = warden_file(w);
  REQUIRE(n.segments.size() == 4);
  CHECK(!n.segments[0].derived);
  for (std::size_t i = 1; i < 4; ++i) CHECK(n.segments[i].derived);
  CHECK(std::count_if(n.segments.begin(), n.segments.end(), [](const Segment& s) { return s.when.source != std::vector<std::string>{"true"}; }) == 1);
}

TEST_CASE("0009: the deriver opens nothing: each unit keeps its own criteria, and a tie's criteria gate what it brings") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) { derived(files); });
  const std::vector<OpenUnit> fresh = open_at(w, "fresh");
  REQUIRE(find(fresh, "lore.things.test_bridge.toll_bridge") != nullptr);
  CHECK(find(fresh, "lore.things.test_bridge.toll_bridge")->certainty == Certainty::Fact);
  REQUIRE(find(fresh, "lore.peoples.tollfolk.wardens#trade") != nullptr);
  CHECK(find(fresh, "lore.peoples.tollfolk.wardens#trade")->certainty == Certainty::Rumour);
  // His own line stands beside what is derived.
  CHECK(find(fresh, "post") != nullptr);
  // Shut at a fresh game: the oath (his tie opens with the castle's fall), the ford (its own criteria), the burning
  // (spoiler 2, behind its flags) and the drift (two runes, or standing in the snowfield).
  CHECK(find(fresh, "lore.peoples.tollfolk.wardens#oath") == nullptr);
  CHECK(find(fresh, "lore.things.test_bridge.gully_ford") == nullptr);
  CHECK(find(fresh, "lore.history.test_age.burning") == nullptr);
  CHECK(find(fresh, "lore.places.snowfield.test_drift") == nullptr);
  // With the castle fallen he knows of it, so the tie holds, but the oath's own criteria (the lake's queen fallen)
  // do not yet; the ford's own criteria hold.
  const std::vector<OpenUnit> later = open_at(w, "after_godrick");
  CHECK(find(later, "lore.peoples.tollfolk.wardens#oath") == nullptr);
  const std::vector<OpenUnit> two = open_at(w, "two_runes");
  REQUIRE(find(two, "lore.peoples.tollfolk.wardens#oath") != nullptr);
  CHECK(find(two, "lore.peoples.tollfolk.wardens#oath")->certainty == Certainty::Fact);
  REQUIRE(find(later, "lore.things.test_bridge.gully_ford") != nullptr);
  CHECK(find(later, "lore.things.test_bridge.gully_ford")->certainty == Certainty::Rumour);
  CHECK(find(later, "lore.history.test_age.burning") == nullptr);
}

TEST_CASE("0009: a rumour of the road becomes a fact when the bond that tells it opens") {
  // The ford is his home's rumour, and a fact to the bridge's keeper; his keeping opens with the lake's queen fallen.
  std::string keeper = kWarden;
  const std::string from = "when = [\"knows('castle_fallen')\"]";
  keeper.replace(keeper.find(from), from.size(), "when = [\"boss('rennala')\"]");
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    derived(files, keeper);
    swap_text(files, "knowledge/lore/things/test_bridge.toml", "audience = [\"home:limgrave~rumour\"]",
              "audience = [\"home:limgrave~rumour\", \"tie:lore.things.test_bridge.toll_bridge/keeper\"]");
  });
  // Given twice: once by the road, once behind the bond. A unit no surer behind a bond is given once.
  const std::vector<std::string> got = given(w);
  CHECK(std::count(got.begin(), got.end(), "rumour things.test_bridge.gully_ford#base") == 1);
  CHECK(std::count(got.begin(), got.end(), "fact things.test_bridge.gully_ford#base") == 1);
  CHECK(std::count(got.begin(), got.end(), "fact things.test_bridge.toll_bridge#base") == 1);
  // One line in a prompt at any state: the rumour until the bond opens, then the fact.
  const auto fords = [](const std::vector<OpenUnit>& units) {
    return std::count_if(units.begin(), units.end(), [](const OpenUnit& u) { return u.id == "lore.things.test_bridge.gully_ford"; });
  };
  const std::vector<OpenUnit> before = open_at(w, "after_godrick");
  REQUIRE(fords(before) == 1);
  CHECK(find(before, "lore.things.test_bridge.gully_ford")->certainty == Certainty::Rumour);
  const std::vector<OpenUnit> after = open_at(w, "two_runes");
  REQUIRE(fords(after) == 1);
  CHECK(find(after, "lore.things.test_bridge.gully_ford")->certainty == Certainty::Fact);
}

TEST_CASE("0009: an involvement from inside keeps the outside account away, even the road's word") {
  const auto with_tie = [](const std::string& to, const std::string& extra) {
    std::string keeper = kWarden;
    const std::string from = "to   = \"lore.things.test_bridge.toll_bridge\"\nas   = \"keeper\"\nwhen = [\"knows('castle_fallen')\"]";
    REQUIRE(keeper.find(from) != std::string::npos);
    keeper.replace(keeper.find(from), from.size(), "to   = \"" + to + "\"\nwhen = [\"boss('rennala')\"]\n" + extra);
    return keeper;
  };
  SUBCASE("the whole entry") {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      derived(files, with_tie("lore.things.test_bridge.toll_bridge", "inside = true\n"));
    });
    // His kind would give him the bridge at once; his keeping of it from inside gives it only when that opens.
    CHECK(find(open_at(w, "fresh"), "lore.things.test_bridge.toll_bridge") == nullptr);
    CHECK(find(open_at(w, "after_godrick"), "lore.things.test_bridge.toll_bridge#watch") == nullptr);
    const std::vector<OpenUnit> after = open_at(w, "two_runes");
    REQUIRE(find(after, "lore.things.test_bridge.toll_bridge") != nullptr);
    CHECK(find(after, "lore.things.test_bridge.toll_bridge")->certainty == Certainty::Fact);
    const std::vector<std::string> got = given(w);
    CHECK(std::count(got.begin(), got.end(), "fact things.test_bridge.toll_bridge#base") == 1);
    // What his kind and the land give of other things is his as before.
    CHECK(find(open_at(w, "fresh"), "lore.peoples.tollfolk.wardens#trade") != nullptr);
  }
  SUBCASE("one part of it") {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      derived(files, with_tie("lore.things.test_bridge.toll_bridge#watch", "inside = true\n"));
    });
    const std::vector<OpenUnit> fresh = open_at(w, "fresh");
    CHECK(find(fresh, "lore.things.test_bridge.toll_bridge") != nullptr);
    CHECK(find(fresh, "lore.things.test_bridge.toll_bridge#watch") == nullptr);
    CHECK(find(open_at(w, "two_runes"), "lore.things.test_bridge.toll_bridge#watch") != nullptr);
  }
  SUBCASE("a part with an audience of its own, by an involvement in that part") {
    // The oath is for the bridge's keepers; one sworn to the oath itself, from inside, has it when that opens.
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      derived(files, with_tie("lore.peoples.tollfolk.wardens#oath", "inside = true\n"));
    });
    CHECK(find(open_at(w, "fresh"), "lore.peoples.tollfolk.wardens#oath") == nullptr);
    const std::vector<OpenUnit> after = open_at(w, "two_runes");
    REQUIRE(find(after, "lore.peoples.tollfolk.wardens#oath") != nullptr);
    CHECK(find(after, "lore.peoples.tollfolk.wardens#oath")->certainty == Certainty::Fact);
    const std::vector<std::string> got = given(w);
    CHECK(std::count(got.begin(), got.end(), "fact peoples.tollfolk.wardens#oath") == 1);
  }
  SUBCASE("far takes nothing of it either") {
    std::string far = with_tie("lore.things.test_bridge.toll_bridge", "inside = true\n");
    const std::string kinds = "kinds = [\"tollkeeper\"]";
    far.replace(far.find(kinds), kinds.size(), "kinds = [\"far\"]");
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) { derived(files, far); });
    const std::vector<std::string> got = given(w);
    CHECK(std::find(got.begin(), got.end(), "rumour things.test_bridge.toll_bridge#base") == got.end());
    CHECK(std::find(got.begin(), got.end(), "fact things.test_bridge.toll_bridge#base") != got.end());
  }
  SUBCASE("it names the criteria that open it, and a part that exists") {
    CHECK(any_has(units_errors([&](std::vector<ContentFile>& files) {
                    std::string keeper = kWarden;
                    const std::string from = "when = [\"knows('castle_fallen')\"]";
                    keeper.replace(keeper.find(from), from.size(), "inside = true");
                    derived(files, keeper);
                  }),
                  "belongs.tie[0].inside: an involvement from inside names the criteria that open it"));
    CHECK(any_has(units_errors([&](std::vector<ContentFile>& files) {
                    derived(files, with_tie("lore.things.test_bridge.toll_bridge#nowhere", ""));
                  }),
                  "belongs.tie[0].to: names no entry of the library, or no part of it"));
  }
}

TEST_CASE("0009: the ground a character knows is its home unless [belongs] says otherwise") {
  const auto land_with = [](const std::string& ground) {
    std::string warden = kWarden;
    const std::string from = "kinds = [\"tollkeeper\"]";
    warden.replace(warden.find(from), from.size(), ground + "kinds = [\"tollkeeper\"]");
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) { derived(files, warden); });
    std::vector<std::string> got = given(w);
    const std::vector<std::string> land = given(w, true);
    got.insert(got.end(), land.begin(), land.end());
    return got;
  };
  const auto holds = [](const std::vector<std::string>& got, std::string_view unit) {
    return std::find(got.begin(), got.end(), unit) != got.end();
  };
  // One who only stands there: no ground as fact, no neighbour's rumour, no line for that region's residents.
  const std::vector<std::string> visitor = land_with("ground = []\n");
  CHECK(!holds(visitor, "fact places.limgrave.roads#base"));
  CHECK(!holds(visitor, "rumour places.stormhill.hill#base"));
  CHECK(!holds(visitor, "rumour things.test_bridge.gully_ford#base"));
  CHECK(holds(visitor, "fact history.shattering.war#base"));
  // One of another country: that ground, and its neighbours by rumour.
  const std::vector<std::string> hill = land_with("ground = [\"stormhill\"]\n");
  CHECK(holds(hill, "fact places.stormhill.hill#base"));
  CHECK(holds(hill, "rumour places.limgrave.roads#base"));
  CHECK(any_has(units_errors([](std::vector<ContentFile>& files) {
                  std::string warden = kWarden;
                  const std::string from = "kinds = [\"tollkeeper\"]";
                  warden.replace(warden.find(from), from.size(), "ground = [\"nowhere\"]");
                  derived(files, warden);
                }),
                "belongs.ground: names no region"));
}

TEST_CASE("O203: a country known only as told gives what `been` would give, as rumour at best") {
  const auto with = [](const std::string& lists) {
    std::string warden = kWarden;
    const std::string from = "kinds = [\"tollkeeper\"]";
    warden.replace(warden.find(from), from.size(), lists + "kinds = [\"tollkeeper\"]");
    return warden;
  };
  const auto land_with = [&](const std::string& lists) {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) { derived(files, with(lists)); });
    std::vector<std::string> got = given(w);
    const std::vector<std::string> land = given(w, true);
    got.insert(got.end(), land.begin(), land.end());
    return got;
  };
  const auto holds = [](const std::vector<std::string>& got, std::string_view unit) {
    return std::find(got.begin(), got.end(), unit) != got.end();
  };
  // One who has been to the hill country holds its ground as fact; one who was only told of it, as rumour.
  const std::vector<std::string> been = land_with("ground = []\nbeen = [\"stormhill\"]\n");
  CHECK(holds(been, "fact places.stormhill.hill#base"));
  const std::vector<std::string> told = land_with("ground = []\nheard = [\"stormhill\"]\n");
  CHECK(holds(told, "rumour places.stormhill.hill#base"));
  CHECK(!holds(told, "fact places.stormhill.hill#base"));
  // No neighbour's rumour comes of it: the grassland lies beside the hill, and is neither ground nor told.
  CHECK(!holds(told, "rumour places.limgrave.roads#base"));
  CHECK(!holds(told, "fact places.limgrave.roads#base"));
  // A line for a country's residents reaches one told of that country, never surer than rumour.
  const std::vector<std::string> grass = land_with("ground = []\nheard = [\"limgrave\"]\n");
  CHECK(holds(grass, "rumour places.limgrave.roads#base"));
  CHECK(holds(grass, "rumour things.test_bridge.gully_ford#base"));
  // The path is recorded.
  {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      derived(files, with("ground = []\nheard = [\"limgrave\"]\n"));
    });
    const NpcKnowledge& n = warden_file(w);
    const auto by = [&](std::string_view entry) {
      for (const DerivedPath& p : n.paths) {
        if (w.knowledge.knowledge_files().entries[p.entry].id == entry) return p.by;
      }
      return std::string("none");
    };
    CHECK(by("lore.places.limgrave.roads") == "heard");
    CHECK(by("lore.things.test_bridge.gully_ford") == "heard, home:limgrave");
  }
  // The words are checked: a region of regions.toml, and none the character knows at first hand.
  const auto errors = [&](const std::string& lists) {
    return units_errors([&](std::vector<ContentFile>& files) { derived(files, with(lists)); });
  };
  CHECK(any_has(errors("heard = [\"nowhere\"]\n"), "belongs.heard: names no region"));
  CHECK(any_has(errors("ground = [\"stormhill\"]\nheard = [\"stormhill\"]\n"), "belongs.heard: `stormhill` is also its ground or been"));
  CHECK(any_has(errors("ground = []\nbeen = [\"stormhill\"]\nheard = [\"stormhill\"]\n"), "belongs.heard: `stormhill` is also its ground or been"));
  CHECK(any_has(errors("heard = [\"limgrave\"]\n"), "belongs.heard: `limgrave` is its persona's home"));
  CHECK(errors("ground = []\nheard = [\"limgrave\"]\n").empty());
}

TEST_CASE("0009: each derived unit records the path that gave it") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) { derived(files); });
  const NpcKnowledge& n = warden_file(w);
  const auto path = [&](std::string_view entry, std::string_view part) -> const DerivedPath* {
    for (const DerivedPath& p : n.paths) {
      const LoreEntry& e = w.knowledge.knowledge_files().entries[p.entry];
      if (e.id == entry && e.parts[p.lore_part].id == part) return &p;
    }
    return nullptr;
  };
  CHECK(n.paths.size() == n.linked.size());
  const DerivedPath* bridge = path("lore.things.test_bridge.toll_bridge", "base");
  REQUIRE(bridge != nullptr);
  CHECK(bridge->by == "kind:tollkeeper");
  CHECK(bridge->gate.empty());
  CHECK(bridge->certainty == Certainty::Fact);
  const DerivedPath* oath = path("lore.peoples.tollfolk.wardens", "oath");
  REQUIRE(oath != nullptr);
  CHECK(oath->by == "tie:lore.things.test_bridge.toll_bridge/keeper");
  CHECK(oath->gate == "belongs.tie[0]");
  const DerivedPath* drift = path("lore.places.snowfield.test_drift", "base");
  REQUIRE(drift != nullptr);
  CHECK(drift->by == "near");
  CHECK(drift->certainty == Certainty::Rumour);
  const DerivedPath* roads = path("lore.places.limgrave.roads", "base");
  REQUIRE(roads != nullptr);
  CHECK(roads->by == "ground");
}

TEST_CASE("0009: one who wanders far takes the level-0 lines no other path gives, as rumour") {
  std::string far = kWarden;
  const std::string from = "kinds = [\"tollkeeper\"]";
  far.replace(far.find(from), from.size(), "kinds = [\"far\"]");
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) { derived(files, far); });
  std::vector<std::string> got = given(w);
  const std::vector<std::string> land = given(w, true);
  got.insert(got.end(), land.begin(), land.end());
  // The bridge is level 0 with an audience he does not meet: rumour. The ford is level 1: his home's rule gives it,
  // and far would not. The stranger's entry names no audience: not even far takes it.
  CHECK(std::find(got.begin(), got.end(), "rumour things.test_bridge.toll_bridge#base") != got.end());
  CHECK(std::find(got.begin(), got.end(), "rumour things.test_bridge.gully_ford#base") != got.end());
  CHECK(std::none_of(got.begin(), got.end(), [](const std::string& s) { return s.find("waiting_stranger") != std::string::npos; }));
  // His keeping of the bridge is an involvement in it: it gives the bridge itself as fact, behind the tie's criteria,
  // beside the rumour of the road.
  CHECK(std::find(got.begin(), got.end(), "fact things.test_bridge.toll_bridge#base") != got.end());
  const NpcKnowledge& n = warden_file(w);
  CHECK(std::any_of(n.paths.begin(), n.paths.end(), [](const DerivedPath& p) { return p.by == "tie" && p.gate == "belongs.tie[0]"; }));
}

TEST_CASE("0009: what only a faction or a bond holds is no talk of the road, and far leaves it out") {
  const auto rumour_of_the_bridge = [](const std::string& audience) {
    std::string far = kWarden;
    const std::string from = "kinds = [\"tollkeeper\"]";
    far.replace(far.find(from), from.size(), "kinds = [\"far\"]");
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      derived(files, far);
      swap_text(files, "knowledge/lore/things/test_bridge.toml", "audience = [\"kind:tollkeeper\"]", "audience = " + audience);
    });
    const std::vector<std::string> got = given(w);
    return std::find(got.begin(), got.end(), "rumour things.test_bridge.toll_bridge#base") != got.end();
  };
  CHECK(rumour_of_the_bridge("[\"kind:tollkeeper\"]"));
  CHECK_FALSE(rumour_of_the_bridge("[\"faction:roundtable\"]"));
  CHECK_FALSE(rumour_of_the_bridge("[\"faction:roundtable\", \"tie:lore.peoples.tollfolk.wardens/keeper\"]"));
  CHECK(rumour_of_the_bridge("[\"faction:roundtable\", \"kind:tollkeeper~rumour\"]"));  // others hold it too
}

TEST_CASE("0009: a place's own audience stands in the place rule's stead") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    derived(files);
    swap_text(files, "knowledge/lore/places/snowfield.toml", "id      = \"lore.places.snowfield.test_drift\"\n",
              "id      = \"lore.places.snowfield.test_drift\"\naudience = [\"kind:tollkeeper~belief\"]\n");
  });
  // A neighbour of the snowfield would hold the drift as rumour by the place rule; with an audience of its own the
  // entry is his by that alone.
  const std::vector<std::string> got = given(w);
  CHECK(std::find(got.begin(), got.end(), "belief places.snowfield.test_drift#base") != got.end());
  CHECK(std::find(got.begin(), got.end(), "rumour places.snowfield.test_drift#base") == got.end());
}

TEST_CASE("0009: the words are closed, and a derived file links nothing by hand") {
  const auto errors_with = [](const std::string& from, const std::string& to) {
    return units_errors([&](std::vector<ContentFile>& files) {
      std::string warden = kWarden;
      const auto at = warden.find(from);
      REQUIRE_MESSAGE(at != std::string::npos, from);
      warden.replace(at, from.size(), to);
      derived(files, warden);
    });
  };
  CHECK_MESSAGE(any_has(errors_with("kinds = [\"tollkeeper\"]", "kinds = [\"smuggler\"]"), "belongs.kinds: names no kind"),
                "an unknown kind");
  CHECK_MESSAGE(any_has(errors_with("kinds = [\"tollkeeper\"]", "been = [\"nowhere\"]"), "belongs.been: names no region"),
                "an unknown region");
  CHECK_MESSAGE(any_has(errors_with("to   = \"lore.things.test_bridge.toll_bridge\"", "to   = \"lore.things.test_bridge.none\""),
                        "belongs.tie[0].to: names no entry of the library, or no part of it"),
                "a tie to no entry");
  CHECK_MESSAGE(any_has(errors_with("priority  = 80\n", "priority  = 80\nlink      = [\"lore.peoples.tollfolk.wardens\"]\n"),
                        "links nothing by hand"),
                "a hand link beside [belongs]");
  const auto audience_errors = [](const std::string& value) {
    return units_errors([&](std::vector<ContentFile>& files) {
      derived(files);
      swap_text(files, "knowledge/lore/history/test_age.toml", "audience = [\"all\"]", "audience = [" + value + "]");
    });
  };
  CHECK(any_has(audience_errors("\"everyone\""), "audience[0]: is all, heard, kind:"));
  CHECK(any_has(audience_errors("\"kind:smuggler\""), "audience[0]: names no kind"));
  CHECK(any_has(audience_errors("\"home:nowhere\""), "audience[0]: names no region"));
  CHECK(any_has(audience_errors("\"tie:lore.things.test_bridge.none\""), "audience[0]: names no entry"));
  CHECK(any_has(audience_errors("\"all~surely\""), "audience[0]: is all, heard, kind:"));
  CHECK(audience_errors("\"race:human~belief\", \"faction:merchants\"").empty());
  // Races and factions are the words of identity/types.toml's [tags], as a persona's tags are.
  CHECK(any_has(audience_errors("\"race:elf\""), "audience[0]: is no race of identity/types.toml's [tags]"));
  CHECK(any_has(audience_errors("\"faction:smugglers\""), "audience[0]: is no faction of identity/types.toml's [tags]"));
  CHECK_MESSAGE(any_has(errors_with("[[belongs.tie]]", "[[belongs.also]]\nfaction = \"smugglers\"\n\n[[belongs.tie]]"),
                        "belongs.also[0].faction: is no faction of identity/types.toml's [tags]"),
                "an unknown faction in [belongs]");
}

TEST_CASE("0009: an audience selector, parsed") {
  const auto a = parse_audience("tie:lore.figures.strangers.waiting_stranger/sworn~rumour");
  REQUIRE(a.has_value());
  CHECK(a->who == Audience::Who::Tie);
  CHECK(a->word == "lore.figures.strangers.waiting_stranger");
  CHECK(a->as == "sworn");
  CHECK(a->certainty == Certainty::Rumour);
  CHECK(parse_audience("heard")->certainty == Certainty::Rumour);
  CHECK(parse_audience("all")->certainty == Certainty::Fact);
  CHECK(!parse_audience("heard~belief").has_value());
  CHECK(!parse_audience("tie:lore.figures.strangers.waiting_stranger#base").has_value());
  CHECK(!parse_audience("kind:").has_value());
}

TEST_CASE("0009: a text's `inside` is given to one who is in the thing, and to no one else") {
  const std::string base = "text    = \"A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.\"\n";
  const std::string base_inside = "You keep the gate of the stone bridge, and its toll is yours to ask.";
  const std::string later = "    text    = \"No one of the castle keeps the bridge's watch any longer.\"\n";
  const std::string later_inside = "You keep the bridge's watch alone now.";
  const std::string bridge_file = "knowledge/lore/things/test_bridge.toml";
  const std::string bridge = "lore.things.test_bridge.toll_bridge";
  const auto with_inside = [&](std::vector<ContentFile>& files) {
    swap_text(files, bridge_file, base, base + "inside  = \"" + base_inside + "\"\n");
    swap_text(files, bridge_file, later, later + "    inside  = \"" + later_inside + "\"\n");
  };
  // The keeper's tie, from inside: it opens at the lake queen's fall.
  std::string keeper = kWarden;
  const std::string from = "when = [\"knows('castle_fallen')\"]";
  REQUIRE(keeper.find(from) != std::string::npos);
  keeper.replace(keeper.find(from), from.size(), "when = [\"boss('rennala')\"]\ninside = true");

  SUBCASE("by an involvement from inside") {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      with_inside(files);
      derived(files, keeper);
    });
    const std::vector<OpenUnit> open = open_at(w, "two_runes");
    const OpenUnit* own = find(open, bridge);
    REQUIRE(own != nullptr);
    CHECK(own->text == base_inside);
    CHECK(own->inside);
    // A version has its own: the one that holds now gives its inside; the first, which has none, would give its text.
    const OpenUnit* watch = find(open, bridge + "#watch");
    REQUIRE(watch != nullptr);
    CHECK(watch->version == 1);
    CHECK(watch->text == later_inside);
    CHECK(watch->inside);
    // The text by id, for the memory job's context line, is the one the character was given.
    CHECK(w.knowledge.unit_text("test_tollwarden", bridge, -1) == base_inside);
    CHECK(w.knowledge.unit_text("test_tollwarden", bridge + "#watch", 1) == later_inside);
    CHECK(w.knowledge.unit_text("test_tollwarden", bridge + "#watch", 0) == "Men of the castle keep the watch on the bridge.");
    CHECK(w.knowledge.unit_text("test_stake", bridge, -1) != base_inside);
    // Told from inside, it goes before the library's lines at an equal score, as the character's own text does.
    const FlagState fs = units_state(w, "two_runes");
    const std::vector<std::string> said = {"What is the toll?"};
    TurnTalk talk;
    talk.player = said;
    const std::vector<KnowledgeLine> lines =
        w.knowledge.knowledge_lines(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs), talk);
    std::vector<std::string> chosen;
    for (const KnowledgeLine& l : lines) {
      if (l.topic && l.score == 4) chosen.push_back(l.id);
    }
    REQUIRE(chosen.size() >= 2);
    CHECK(chosen[0] == bridge);
    CHECK(lines[1].text == base_inside);
  }
  SUBCASE("by any other way, the text as others know it") {
    const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
      with_inside(files);
      derived(files);  // his tie is no involvement from inside, and his kind gives him the bridge
    });
    for (const char* state : {"fresh", "two_runes"}) {
      CAPTURE(state);
      const std::vector<OpenUnit> open = open_at(w, state);
      const OpenUnit* own = find(open, bridge);
      REQUIRE(own != nullptr);
      CHECK(own->text == "A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.");
      CHECK(!own->inside);
    }
    CHECK(w.knowledge.unit_text("test_tollwarden", bridge, -1) != base_inside);
  }
  SUBCASE("it stands beside a text of the library, under the text's cap") {
    const auto errors = [&](const std::string& path, const std::string& at, const std::string& more) {
      return units_errors([&](std::vector<ContentFile>& files) { swap_text(files, path, at, at + more); });
    };
    CHECK(any_has(errors(bridge_file, "  id      = \"repairs\"\n", "  inside  = \"You mend it.\"\n"),
                  "entry[0].part[1].inside: stands beside the text it is the inside of"));
    CHECK(any_has(errors(bridge_file, base, "inside  = \"\"\n"), "entry[0].inside: is empty"));
    CHECK(any_has(errors(bridge_file, base, "inside  = \"You " + std::string(300, 'a') + "\"\n"),
                  "entry[0].inside: is longer than 300 characters"));
    CHECK(any_has(errors("knowledge/npcs/test_tollwarden.toml",
                         "text      = \"The toll at the bridge is two coins for a traveller and four for a cart.\"\n",
                         "inside    = \"You take the toll.\"\n"),
                  "inside"));
  }
}

TEST_CASE("e406: asked after their own people, the pick reads the lines the speaker holds from inside, and no others") {
  const std::string base = "text    = \"A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.\"\n";
  const std::string own = "You keep the gate of the stone bridge, and its toll is yours to ask.";
  const auto world = [&](const std::string& kin, bool keeper) {
    return units_world_with([&](std::vector<ContentFile>& files) {
      for (ContentFile& f : files) {
        if (f.path == kAliasesPath) f.text = "schema = 1\n" + kin;
      }
      swap_text(files, "knowledge/lore/things/test_bridge.toml", base, base + "inside  = \"" + own + "\"\n");
      if (!keeper) return;
      std::string p = kWarden;
      const std::string from = "when = [\"knows('castle_fallen')\"]";
      REQUIRE(p.find(from) != std::string::npos);
      p.replace(p.find(from), from.size(), "when = [\"true\"]\ninside = true");
      derived(files, p);
    });
  };
  const auto texts = [](const UnitsWorld& w, const std::string& npc, const std::vector<std::string>& player) {
    const FlagState fs = units_state(w, "fresh");
    TurnTalk talk;
    talk.player = player;
    std::vector<std::string> out;
    for (const KnowledgeLine& l : w.knowledge.knowledge_lines(units_subject(w, npc), fs, w.knowledge.derive(fs), talk)) {
      if (l.topic && l.score >= kPickNewest) out.push_back(l.text);
    }
    return out;
  };
  const std::string phrases = "kin = [\"your people\", \"your kind\"]\n";
  const UnitsWorld w = world(phrases, true);
  REQUIRE(w.knowledge.kin().size() == 2);
  CHECK(texts(w, "test_tollwarden", {"What happened to your people?"}) == std::vector<std::string>{own});
  CHECK(texts(w, "test_tollwarden", {"What a fine day."}).empty());
  CHECK(texts(w, "test_tollwarden", {"What happened to your people?", "What a fine day."}).empty());  // the newest line alone
  CHECK(texts(world("", true), "test_tollwarden", {"What happened to your people?"}).empty());
  // One who holds the same bridge as others do is asked after nothing they know.
  CHECK(texts(w, "test_stake", {"What happened to your people?"}).empty());
}

TEST_CASE("O246: each who holds a library text holds one of its tales, always the same one, and the page tells all") {
  const std::string file = "knowledge/lore/things/test_bridge.toml";
  const std::string bridge = "lore.things.test_bridge.toll_bridge";
  const std::string base = "text    = \"A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.\"\n";
  const std::string text = "A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.";
  const std::vector<std::string> tales = {"Some say giants built it.", "Some say it was here before the gully."};
  const std::string row = "tales   = [\"" + tales[0] + "\", \"" + tales[1] + "\"]\n";
  const std::string first = "    text = \"Men of the castle keep the watch on the bridge.\"\n";
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    swap_text(files, file, base, base + row);
    swap_text(files, file, first, first + "    tales = [\"Some say they sleep.\", \"Some say they drink.\"]\n");
    derived(files);
  });
  const std::vector<OpenUnit> open = open_at(w, "fresh");
  const OpenUnit* own = find(open, bridge);
  REQUIRE(own != nullptr);
  CHECK((own->text == text + " " + tales[0] || own->text == text + " " + tales[1]));
  // By id, for the memory job's context line: the same words, and the same again.
  CHECK(w.knowledge.unit_text("test_tollwarden", bridge, -1) == own->text);
  const OpenUnit* watch = find(open, bridge + "#watch");
  REQUIRE(watch != nullptr);
  CHECK(watch->text.rfind("Men of the castle keep the watch on the bridge. Some say they ", 0) == 0);
  CHECK(w.knowledge.unit_text("test_tollwarden", bridge + "#watch", 0) == watch->text);
  CHECK(w.knowledge.unit_text("test_tollwarden", bridge + "#watch", 1) == "No one of the castle keeps the bridge's watch any longer.");

  // Over many characters and lines both tales are told, about as often, and characters don't fall into camps of one
  // mind on every line (two of the forty may agree by chance; FNV-1a alone made two to four camps of them all).
  KnVersion v;
  v.text = text;
  v.tales = tales;
  int firsts = 0;
  std::set<std::string> camps;
  for (int who = 0; who < 40; ++who) {
    std::string camp;
    for (int line = 0; line < 16; ++line) {
      const std::string said = told_to(v, "npc_" + std::to_string(who), "lore.a.b.c#" + std::to_string(line));
      CHECK(said == told_to(v, "npc_" + std::to_string(who), "lore.a.b.c#" + std::to_string(line)));
      camp += said.back() == tales[0].back() && said.find("giants") != std::string::npos ? '0' : '1';
    }
    firsts += static_cast<int>(std::count(camp.begin(), camp.end(), '0'));
    camps.insert(camp);
  }
  CHECK(firsts > 40 * 16 * 2 / 5);
  CHECK(firsts < 40 * 16 * 3 / 5);
  CHECK(camps.size() >= 38);
  v.tales.clear();
  CHECK(told_to(v, "npc_1", bridge) == text);

  // What the files are held to.
  const auto errors = [&](const std::string& at, const std::string& more) {
    return units_errors([&](std::vector<ContentFile>& files) { swap_text(files, file, at, at + more); });
  };
  CHECK(any_has(errors(base, "tales   = [\"Some say giants built it.\"]\n"), "entry[0].tales"));
  CHECK(any_has(errors(base, "tales   = [\"Some say giants built it\", \"Some say not.\"]\n"),
                "entry[0].tales[0]: is a sentence, with its stop"));
  CHECK(any_has(errors(base, "tales   = [\"Some say not.\", \"Some say not.\"]\n"), "entry[0].tales[1]: stands twice"));
  CHECK(any_has(units_errors([&](std::vector<ContentFile>& files) {
                  swap_text(files, file, base, "text    = \"A" + std::string(170, 'a') + ".\"\ntales   = [\"Some say not.\", \"Some say " +
                                                   std::string(145, 'a') + ".\"]\n");
                }),
                "entry[0].tales[1]: is longer, with its text, than 300 characters"));
  CHECK(any_has(errors("  id      = \"repairs\"\n", "  tales   = [\"Some say not.\", \"Some say so.\"]\n"),
                "entry[0].part[1].tales: stand beside the text they belong to"));
}

TEST_CASE("B123: a library text said in other words: each who holds it has one wording, always the same, and the page has the text") {
  const std::string file = "knowledge/lore/things/test_bridge.toml";
  const std::string bridge = "lore.things.test_bridge.toll_bridge";
  const std::string base = "text    = \"A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.\"\n";
  const std::string text = "A stone bridge crosses the gully east of the crossroads, and a toll is asked at its gate.";
  const std::vector<std::string> said = {"East of the crossroads the gully has a bridge of stone, and its gate asks a toll.",
                                         "Whoever crosses the gully by the stone bridge pays at the gate."};
  const std::string row = "said    = [\"" + said[0] + "\", \"" + said[1] + "\"]\n";
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) {
    swap_text(files, file, base, base + row);
    derived(files);
  });
  const std::vector<OpenUnit> open = open_at(w, "fresh");
  const OpenUnit* own = find(open, bridge);
  REQUIRE(own != nullptr);
  CHECK((own->text == text || own->text == said[0] || own->text == said[1]));
  CHECK(w.knowledge.unit_text("test_tollwarden", bridge, -1) == own->text);

  // The text and both its wordings are told, about as often as one another.
  KnVersion v;
  v.text = text;
  v.said = said;
  std::map<std::string, int> told;
  for (int who = 0; who < 40; ++who) {
    for (int line = 0; line < 16; ++line) {
      const std::string one = told_to(v, "npc_" + std::to_string(who), "lore.a.b.c#" + std::to_string(line));
      CHECK(one == told_to(v, "npc_" + std::to_string(who), "lore.a.b.c#" + std::to_string(line)));
      ++told[one];
    }
  }
  REQUIRE(told.size() == 3);
  for (const std::string& one : {text, said[0], said[1]}) {
    CHECK(told[one] > 40 * 16 / 4);
    CHECK(told[one] < 40 * 16 * 5 / 12);
  }

  // What the files are held to.
  const auto errors = [&](const std::string& at, const std::string& more) {
    return units_errors([&](std::vector<ContentFile>& files) { swap_text(files, file, at, at + more); });
  };
  CHECK(any_has(errors(base, "said    = [\"A bridge of stone\"]\n"), "entry[0].said[0]: is a sentence, with its stop"));
  CHECK(any_has(errors(base, "said    = [\"" + text + "\"]\n"), "entry[0].said[0]: stands twice"));
  CHECK(any_has(errors(base, row + "tales   = [\"Some say not.\", \"Some say so.\"]\n"), "entry[0].said: never beside `tales`"));
  CHECK(any_has(errors("  id      = \"repairs\"\n", "  said    = [\"It is mended.\"]\n"),
                "entry[0].part[1].said: stands beside the text it says again"));
}

TEST_CASE("O246: a character is never given a line its [belongs] keeps from it, by any path") {
  const std::string bridge = "lore.things.test_bridge.toll_bridge";
  const auto held = [&](const std::string& without) {
    std::string warden = kWarden;
    const std::string kinds = "kinds = [\"tollkeeper\"]\n";
    warden.replace(warden.find(kinds), kinds.size(), kinds + without);
    return units_world_with([&](std::vector<ContentFile>& files) { derived(files, warden); });
  };
  for (const char* state : {"fresh", "two_runes"}) {
    CAPTURE(state);
    const std::vector<OpenUnit> all = open_at(held(""), state);
    CHECK(find(all, bridge) != nullptr);
    CHECK(find(all, bridge + "#watch") != nullptr);
    // One part alone; and an entry, with every part of it.
    const std::vector<OpenUnit> less = open_at(held("without = [\"" + bridge + "#watch\"]\n"), state);
    CHECK(find(less, bridge) != nullptr);
    CHECK(find(less, bridge + "#watch") == nullptr);
    for (const OpenUnit& u : open_at(held("without = [\"" + bridge + "\"]\n"), state)) {
      CHECK(u.id.rfind(bridge, 0) != 0);
    }
  }
  // One that names nothing it would be given is said to; one that names nothing at all is refused.
  const UnitsWorld idle = held("without = [\"lore.figures.strangers.waiting_stranger\", \"" + bridge + "\"]\n");
  const std::span<const Knowledge::Note> notes = idle.knowledge.notes();
  const auto said = std::count_if(notes.begin(), notes.end(), [](const Knowledge::Note& n) {
    return n.unheld && n.at.problem.find("belongs.without[") != std::string::npos;
  });
  CHECK(said == 1);
  CHECK(any_has(units_errors([&](std::vector<ContentFile>& files) {
                  std::string warden = kWarden;
                  const std::string kinds = "kinds = [\"tollkeeper\"]\n";
                  warden.replace(warden.find(kinds), kinds.size(), kinds + "without = [\"lore.things.test_bridge.gate\"]\n");
                  derived(files, warden);
                }),
                "belongs.without[0]: names no entry or part of the library"));
}

TEST_CASE("O246: a character's own story stands in for the library's line while it is open") {
  const std::string bridge = "lore.things.test_bridge.toll_bridge";
  std::string warden = kWarden;
  warden.insert(warden.find("[belongs]"),
                "[[segment]]\nid = \"built\"\nblock = \"self\"\nwhen = [\"knows('castle_fallen')\"]\nspoiler = 1\n"
                "over = [\"" + bridge + "\", \"lore.peoples.tollfolk.wardens#oath\"]\n"
                "text = \"You know who built the bridge: your own grandfather did.\"\n\n");
  const UnitsWorld w = units_world_with([&](std::vector<ContentFile>& files) { derived(files, warden); });
  CHECK(find(open_at(w, "fresh"), bridge) != nullptr);
  CHECK(find(open_at(w, "fresh"), "built") == nullptr);
  const std::vector<OpenUnit> open = open_at(w, "after_godrick");
  const OpenUnit* own = find(open, "built");
  REQUIRE(own != nullptr);
  CHECK(own->block == UnitBlock::Self);
  for (const OpenUnit& u : open) {
    CHECK(u.id.rfind(bridge, 0) != 0);
    CHECK(u.id != "lore.peoples.tollfolk.wardens#oath");
  }
}
