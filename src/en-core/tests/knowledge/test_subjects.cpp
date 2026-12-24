// Proposal 0010 §2.1, the references: what each library entry is about, as closed subject keys the pick can match
// against a turn's situation. The fixtures' bridge with subjects laid over it here; invented data throughout.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "units_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

const std::string kBridge = "knowledge/lore/things/test_bridge.toml";
const std::string kBridgeId = "id      = \"lore.things.test_bridge.toll_bridge\"\n";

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

std::vector<std::string> errors_with(const std::string& subjects) {
  return units_errors([&](std::vector<ContentFile>& files) { swap_text(files, kBridge, kBridgeId, kBridgeId + "subjects = [" + subjects + "]\n"); });
}

bool has(const std::vector<std::string>& list, std::string_view w) { return std::find(list.begin(), list.end(), w) != list.end(); }

}  // namespace

TEST_CASE("0010: a library unit carries what it is about") {
  const UnitsWorld w = units_world_with([](std::vector<ContentFile>& files) {
    swap_text(files, kBridge, kBridgeId, kBridgeId + "subjects = [\"npc:test_tollwarden\", \"region:limgrave\", \"w:castle_fallen\", \"boss:godrick\"]\n");
    swap_text(files, kBridge, "  id     = \"watch\"\n", "  id     = \"watch\"\n  subjects = [\"region:stormhill\"]\n");
  });
  const FlagState fs = units_state(w, "fresh");
  const std::vector<OpenUnit> open = w.knowledge.open_units(units_subject(w, "test_tollwarden"), fs, w.knowledge.derive(fs));
  const auto unit = [&](std::string_view id) {
    const auto it = std::find_if(open.begin(), open.end(), [&](const OpenUnit& u) { return u.id == id; });
    REQUIRE_MESSAGE(it != open.end(), id);
    return *it;
  };
  // Its entry's id, then its entry's keys; a part adds its own.
  const OpenUnit base = unit("lore.things.test_bridge.toll_bridge");
  CHECK(base.subjects == std::vector<std::string>{"lore.things.test_bridge.toll_bridge", "npc:test_tollwarden", "region:limgrave",
                                                  "w:castle_fallen", "boss:godrick"});
  const OpenUnit watch = unit("lore.things.test_bridge.toll_bridge#watch");
  CHECK(has(watch.subjects, "region:limgrave"));
  CHECK(has(watch.subjects, "region:stormhill"));
  CHECK(!has(base.subjects, "region:stormhill"));
  // The character's own lines are about nothing the library names.
  CHECK(unit("post").subjects.empty());
}

TEST_CASE("0010: a place is about its region and a figure about its profile, with no word needed") {
  const UnitsWorld w = units_world();
  const FlagState fs = units_state(w, "ashen");
  bool place = false;
  for (const NpcKnowledge& n : w.knowledge.knowledge_files().npcs) {
    for (const OpenUnit& u : w.knowledge.open_units(units_subject(w, n.npc), fs, w.knowledge.derive(fs))) {
      if (!u.library) continue;
      REQUIRE(!u.subjects.empty());
      CHECK(u.subjects[0].rfind("lore.", 0) == 0);
      if (u.subjects[0].rfind("lore.places.limgrave.", 0) == 0) {
        CHECK(has(u.subjects, "region:limgrave"));
        place = true;
      }
    }
  }
  CHECK(place);
}

TEST_CASE("0010: subject keys are closed") {
  CHECK(any_has(errors_with("\"castle\""), "entry[0].subjects[0]: is npc:, region:, boss:, w: or q: before an id"));
  CHECK(any_has(errors_with("\"item:lantern\""), "entry[0].subjects[0]: is npc:, region:, boss:, w: or q: before an id"));
  CHECK(any_has(errors_with("\"region:limgrave\", \"region:nowhere\""), "entry[0].subjects[1]: names no region of regions.toml"));
  CHECK(any_has(errors_with("\"boss:nobody\""), "entry[0].subjects[0]: names no boss alias of the catalogue"));
  CHECK(any_has(errors_with("\"w:nothing_fallen\""), "entry[0].subjects[0]: names no world stage"));
  CHECK(any_has(errors_with("\"q:no_road\""), "entry[0].subjects[0]: names no track"));
  // A profile the content does not hold is a note for the lint, as an entry's `about` is, never a refusal.
  CHECK(errors_with("\"npc:someone_later\"").empty());
  CHECK(errors_with("\"npc:test_tollwarden\", \"region:limgrave\", \"boss:godrick\", \"w:castle_fallen\"").empty());
  CHECK(subject_head("region:limgrave") == "region");
  CHECK(subject_head("q:manor") == "q");
  CHECK(subject_head("region:").empty());
  CHECK(subject_head("limgrave").empty());
}

TEST_CASE("0010: the boss bars' table names each bar once, and a boss of the catalogue") {
  const std::string bars = "knowledge/bosses.toml";
  const auto with = [&](const std::string& rows) {
    return units_errors([&](std::vector<ContentFile>& files) { swap_text(files, bars, "schema = 1\n", "schema = 1\n" + rows); });
  };
  const std::string lord = "[[bar]]\nname_id = 904100\nboss    = \"godrick\"\n";
  CHECK(with(lord).empty());
  CHECK(with(lord + "[[bar]]\nname_id = 904101\nboss    = \"godrick\"\n").empty());  // two bars, one boss
  CHECK(any_has(with(lord + lord), "bar[1].name_id: is named twice"));
  CHECK(any_has(with("[[bar]]\nname_id = 904100\nboss    = \"nobody\"\n"), "bar[0].boss: names no boss alias of the catalogue"));
  CHECK(any_has(with("[[bar]]\nname_id = 0\nboss    = \"godrick\"\n"), "bar[0].name_id: must be a whole number from 1 to 2147483647"));
  CHECK(any_has(with("[[bar]]\nname_id = 904100\n"), "bar[0]"));
  // The shipped table: every number of the twelve bosses of the catalogue, by the names check (WHY§1661).
  CHECK(units_world().knowledge.knowledge_files().bars.size() == 17);
}
