// The deriver (proposal 0009 §2.1 to §2.3): a character whose file has [belongs] is given the library's units by
// what it is and by each entry's audience. The fixtures' library and toll-warden, with audiences and a [belongs]
// laid over them here; invented data throughout.
#include <doctest.h>

#include <algorithm>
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
                        "belongs.tie[0].to: names no entry of the library"),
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
