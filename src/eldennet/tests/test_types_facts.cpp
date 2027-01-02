// SPDX-License-Identifier: MIT
// Characters › NPC types' facts (types_facts.hpp) and a row's change on its way to settings.toml and back: the rows in
// their order, what each holds and inherits and from where, and the page's own round trip. The catalogue, the names and
// the choices are invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/core/profile.hpp"
#include "en/overlay/characters.hpp"
#include "en/overlay/space.hpp"
#include "en/shell/types_facts.hpp"

using namespace en;
using core::Allow;
using nlohmann::json;
using shell::SettingsEdit;

namespace {

core::TypeTable catalogue() {
  const core::ContentFile file{std::string(core::kTypesPath), R"(schema = 1
[tags]
race = ["human", "troll"]
faction = ["river_wardens"]

[[type]]
id = "merchant:river"
label = "River trader"
kind = "merchant"
tags = { race = "human", faction = "river_wardens" }
match = { range = [500, 599] }

[[type]]
id = "creature:troll"
label = "Troll"
kind = "creature"
tags = { race = "troll" }
match = { model = 4600 }

[[type]]
id = "boss"
label = "Great foe"
kind = "boss"
tags = {}
match = { rule = "boss" }

[[type]]
id = "summon:npc"
label = "Summoned ally"
kind = "summon"
tags = {}
match = { rule = "summon_npc" }

[[type]]
id = "summon:spirit"
label = "Summoned spirit"
kind = "summon"
tags = {}
match = { rule = "summon_spirit" }

[default.named]
dialogue = true
reactions = true
news = true

[default.merchant]
dialogue = true
reactions = true

[default.creature]
dialogue = false
combat = true

[default.boss]
dialogue = true
combat = true

[default."summon:npc"]
dialogue = true
combat = true

[default."summon:spirit"]
dialogue = false
combat = true
)", core::ContentOrigin::Shipped};
  auto t = core::TypeTable::parse(file, core::CardSet{});
  if (!t) {
    std::string words;
    for (const auto& e : t.error()) words += describe(e) + "; ";
    FAIL(words);
  }
  return std::move(*t);
}

const overlay::TypeRow& row(const overlay::TypeFacts& f, std::string_view key) {
  for (const overlay::TypeRow& r : f.rows) {
    if (r.key == key) return r;
  }
  FAIL("no row " << key);
  return f.rows.front();
}

const overlay::TypeValue& may(const overlay::TypeRow& r, std::string_view id) {
  for (const overlay::TypeValue& v : r.may) {
    if (v.id == id) return v;
  }
  FAIL("no value " << id);
  return r.may.front();
}

const std::vector<shell::NamedSlot> kNamed = {{"bram", "Old Bram"}};

}  // namespace

TEST_CASE("types facts: every kind's row, then its types or names, and the locked last one") {
  const core::TypeTable t = catalogue();
  const overlay::TypeFacts f = shell::type_facts(t, {}, kNamed);
  std::vector<std::string> keys;
  for (const auto& r : f.rows) keys.push_back(r.key);
  CHECK(keys == std::vector<std::string>{"kind.named", "persona.bram", "kind.merchant", "merchant.river",
                                         "kind.humanoid", "kind.creature", "creature.troll", "kind.boss",
                                         "kind.invader", "kind.summon", "summon.npc", "summon.spirit", "kind.mount",
                                         "unknown"});
  CHECK(row(f, "kind.boss").name == "Great foe");  // a kind that is its one type goes by the type's label
  CHECK(row(f, "persona.bram").name == "Old Bram");
  CHECK(row(f, "unknown").locked);
  // News and business are the named characters' alone.
  CHECK(may(row(f, "persona.bram"), "news").inherited == true);
  CHECK_FALSE(may(row(f, "merchant.river"), "news").shown);
}

TEST_CASE("types facts: a character profile's row stands beside the personas', on a slot of its own (NPC §4.5)") {
  const core::TypeTable t = catalogue();
  core::AllowTable player;
  player["character:warden"].keys[static_cast<std::size_t>(Allow::Dialogue)] = false;
  player["mine:p70100"].keys[static_cast<std::size_t>(Allow::Dialogue)] = false;
  const std::vector<shell::NamedSlot> named = {{"bram", "Old Bram"},
                                               {"warden", "a toll-keeper", core::LayerOf::Character},
                                               {"p70100", "Reed Cutter", core::LayerOf::Own}};
  const overlay::TypeFacts f = shell::type_facts(t, player, named);
  const overlay::TypeRow& w = row(f, "character.warden");
  CHECK(w.slot == "character:warden");
  CHECK(w.name == "a toll-keeper");
  CHECK(w.profile);
  CHECK(may(w, "dialogue") == overlay::TypeValue{"dialogue", false, true, ""});
  CHECK(may(row(f, "persona.bram"), "dialogue").own == std::nullopt);
  // One of the player's own, on a slot of its own as well, and nothing of it is locked or left out.
  const overlay::TypeRow& mine = row(f, "mine.p70100");
  CHECK(mine.slot == "mine:p70100");
  CHECK(mine.profile);
  CHECK(may(mine, "dialogue") == overlay::TypeValue{"dialogue", false, true, ""});
  CHECK(may(mine, "news").shown);
}

TEST_CASE("types facts: what is set, what is inherited and from which row") {
  const core::TypeTable t = catalogue();
  core::AllowTable player;
  player["kind:creature"].keys[static_cast<std::size_t>(Allow::Combat)] = false;
  player["creature:troll"].keys[static_cast<std::size_t>(Allow::Dialogue)] = true;
  const overlay::TypeFacts f = shell::type_facts(t, player, kNamed);
  const overlay::TypeRow& troll = row(f, "creature.troll");
  CHECK(may(troll, "combat") == overlay::TypeValue{"combat", std::nullopt, false, "Creature, every type"});
  CHECK(may(troll, "dialogue") == overlay::TypeValue{"dialogue", true, false, ""});  // its own over the shipped
  const overlay::TypeRow& kind = row(f, "kind.creature");
  CHECK(may(kind, "combat") == overlay::TypeValue{"combat", false, true, ""});
  CHECK(may(kind, "dialogue") == overlay::TypeValue{"dialogue", std::nullopt, false, ""});  // not from its type's own
  // A kind whose types differ says so rather than picking one.
  CHECK_FALSE(may(row(f, "kind.summon"), "dialogue").inherited.has_value());
  CHECK(may(row(f, "kind.summon"), "combat").inherited == true);
}

TEST_CASE("types facts: a row's change from the page to the core, the file, and the page again") {
  const core::TypeTable t = catalogue();
  core::Behaviour b;
  overlay::TypeFacts f = shell::type_facts(t, b.allow, kNamed);
  const auto send = [&](std::string_view name, json args) {
    const overlay::TypesResult made = overlay::types_command(name, args, &f);
    CHECK(made.error == "");
    const auto e = shell::allow_edit("allow." + made.slot, made.set);
    REQUIRE(e.has_value());
    CHECK(shell::is_behaviour_key(e->key));
    CHECK(shell::edit_behaviour(b, *e));
    f = shell::type_facts(t, b.allow, kNamed);
    return *e;
  };
  const auto body = [&](std::string_view key, bool moments) { return overlay::types_member_body(&f, key, moments, {}); };
  const json first = body("persona.bram", false);
  const SettingsEdit one =
      send("allow.save", {{"target", "persona.bram"}, {"rev", first["rev"]}, {"doc", {{"news", "off"}}}});
  CHECK(b.allow.at("persona:bram").keys[static_cast<std::size_t>(Allow::News)] == false);
  // The other document's save keeps the first's: a slot's set goes whole.
  const SettingsEdit two = send("allow.save", {{"target", "persona.bram"},
                                               {"rev", body("persona.bram", true)["rev"]},
                                               {"doc", {{"reactions.idle", "off"}, {"reactions.news", "on"}}}});
  CHECK(two.allow->reactions.size() == 2);
  CHECK(two.allow->keys[static_cast<std::size_t>(Allow::News)] == false);
  // The file takes it in place of the slot's old table, and the start reads the same back.
  auto written = shell::edit_settings("schema = 2\n[allow.\"persona:bram\"]\ncombat = false\n"
                                      "[allow.\"kind:creature\"]\ncombat = false\n", {one, two}, false);
  REQUIRE_MESSAGE(written.ok, written.why);
  const auto read = shell::parse_settings(written.text, false);
  CHECK_FALSE(read.refused);
  CHECK(read.settings.behaviour.allow.at("persona:bram") == b.allow.at("persona:bram"));
  CHECK(read.settings.behaviour.allow.size() == 2);  // another slot's table is left alone
  // Reset: the row's set leaves the core and the file.
  const SettingsEdit gone = send("allow.reset", {{"target", "persona.bram"}, {"all", true}, {"confirm", true}});
  CHECK(b.allow.empty());
  written = shell::edit_settings(written.text, {gone}, false);
  REQUIRE_MESSAGE(written.ok, written.why);
  CHECK(written.text.find("bram") == std::string::npos);
  CHECK(shell::parse_settings(written.text, false).settings.behaviour.allow.size() == 1);
}

TEST_CASE("types facts: a save keeps what the file has for the row and the page does not show") {
  const core::TypeTable t = catalogue();
  core::AllowTable player;
  player["merchant:river"].keys[static_cast<std::size_t>(Allow::Tts)] = false;
  player["merchant:river"].keys[static_cast<std::size_t>(Allow::News)] = false;
  player["merchant:river"].reactions[core::Reaction::StageTalk] = false;
  const overlay::TypeFacts f = shell::type_facts(t, player, kNamed);
  const json rev = overlay::types_member_body(&f, "merchant.river", false, {})["rev"];
  const overlay::TypesResult made = overlay::types_command(
      "allow.save", {{"target", "merchant.river"}, {"rev", rev}, {"doc", {{"combat", "off"}}}}, &f);
  CHECK(made.set == json{{"combat", false}, {"news", false}, {"reactions", {{"stage_talk", false}}}, {"tts", false}});
  // And none of the three can be set from the page.
  for (const char* id : {"tts", "news", "reactions.stage_talk"}) {
    CAPTURE(id);
    CHECK(overlay::types_command("allow.save", {{"target", "merchant.river"}, {"rev", rev}, {"doc", {{id, "on"}}}}, &f)
              .error == "invalid_value");
  }
}

TEST_CASE("types facts: every moment set alike is one switch in the file, and values the page never writes are refused") {
  const core::TypeTable t = catalogue();
  overlay::TypeFacts f = shell::type_facts(t, {}, kNamed);
  json all = json::object();
  const json moments = overlay::types_member_body(&f, "merchant.river", true, {});
  for (const json& field : moments["fields"]) all[field["id"].get<std::string>()] = "off";
  CHECK(all.size() == core::kReactionCount - 2);  // news and business are not shown
  const overlay::TypesResult made =
      overlay::types_command("allow.save", {{"target", "merchant.river"}, {"rev", moments["rev"]}, {"doc", all}}, &f);
  CHECK(made.error == "");
  CHECK(made.set == json{{"reactions", false}});
  const auto e = shell::allow_edit("allow.merchant:river", made.set);
  REQUIRE(e.has_value());
  CHECK(shell::edit_settings("", {*e}, false).ok);
  for (const json& bad : {json{{"walk", true}}, json{{"combat", "on"}}, json::array(),
                          json{{"reactions", {{"nobody", false}}}}, json{{"combat", {{"idle", false}}}}}) {
    CAPTURE(bad.dump());
    CHECK_FALSE(shell::allow_edit("allow.boss", bad).has_value());
  }
  // A plain edit under the same key changes nothing, and a set under another key neither.
  core::Behaviour b;
  SettingsEdit plain;
  plain.key = "allow.boss";
  CHECK_FALSE(shell::edit_behaviour(b, plain));
  SettingsEdit stray = *e;
  stray.key = "features.chat";
  CHECK_FALSE(shell::edit_behaviour(b, stray));
}

TEST_CASE("named facts: a later truth may wait for a turn this journey has seen, or for one the file names") {
  using Pairs = std::vector<std::pair<std::string, std::string>>;
  const std::vector<core::Knowledge::LandTurn> land = {
      {"mill_burned", "the burning of the mill", true}, {"bridge_lost", "the loss of the bridge", false}};
  CHECK(shell::turns_for(land, json::object()) == Pairs{{"mill_burned", "the burning of the mill"}});
  const json other = {{"later", {{{"text", "It is gone."}, {"choice", "bridge_lost"}}}}};  // written on another journey
  CHECK(shell::turns_for(land, other).size() == 2);
  const json gone = {{"later", {{{"text", "It is gone."}, {"choice", "no_such_turn"}}}}};
  CHECK(shell::turns_for(land, gone).size() == 1);
  CHECK(shell::turns_for({}, other).empty());
}

TEST_CASE("named facts: the document of a character of the player's own holds the core's fields, by the core's caps") {
  // The two libraries know nothing of each other: the page's list and limits are checked here against the core's.
  REQUIRE(overlay::kOwnDocFields.size() == core::kOwnFields.size());
  overlay::CharacterFacts f;
  overlay::ProfileRow r;
  r.key = "mine.p70100";
  r.name = "Reed Cutter";
  r.own = true;
  r.turns = {{"castle_fallen", "the fall of the castle on the cliffs"}};
  f.rows.push_back(r);
  const json body = overlay::Characters::document_body(&f, r.key);
  REQUIRE(body.at("fields").size() == core::kOwnFields.size() + 1);  // and the switch of a limit of their own
  for (const std::string_view id : core::kOwnFields) {
    CAPTURE(id);
    CHECK(std::count(overlay::kOwnDocFields.begin(), overlay::kOwnDocFields.end(), id) == 1);
    const auto& fields = body.at("fields");
    const auto at = std::find_if(fields.begin(), fields.end(),
                                 [&](const json& x) { return x.at("id").get<std::string>() == id; });
    REQUIRE(at != fields.end());
    const core::OwnCaps caps = core::own_caps(id);
    CHECK(at->value("max_words", 0U) == caps.words);
    CHECK(at->value("max_items", 0U) == caps.items);
    if (caps.chars != 0) CHECK(at->value("max_chars", 0U) == caps.chars);
  }
}
