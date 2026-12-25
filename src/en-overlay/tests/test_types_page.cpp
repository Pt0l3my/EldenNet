// SPDX-License-Identifier: MIT
// Characters › NPC types in EldenNet's space (types_page.hpp; PAGES §4.6.4; O38): the page data, the list, a row's
// profile and its two documents from invented facts, the two commands checked at the one entry point, the change they
// hand the DLL, and what is published and when.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/overlay/space.hpp"
#include "types_fixture.hpp"

using namespace en::overlay;
using nlohmann::json;

namespace {

json field_of(const json& body, std::string_view id) {
  for (const json& f : body["fields"]) {
    if (f["id"] == std::string(id)) return f;
  }
  return json();
}

std::string send(Space& s, const SpaceFacts& f, std::string_view name, const json& args) {
  const json frame{{"v", 1}, {"t", "cmd"}, {"space", "eldennet"}, {"id", 9}, {"name", name}, {"args", args}};
  const auto reply = json::parse(s.command(frame.dump(), f));
  return reply.value("ok", false) ? "ok" : reply.value("error", "?");
}

}  // namespace

TEST_CASE("types page: the page data: the master list, the two documents, the commands") {
  const json pages = json::parse(space_pages());
  const json* page = nullptr;
  for (const json& p : pages["pages"]) {
    if (p["id"] == "characters.types") page = &p;
  }
  REQUIRE(page != nullptr);
  CHECK((*page)["master"]["topic"] == std::string(kTypesList));
  CHECK((*page)["master"]["detail"] == std::string(kTypesFamily));
  REQUIRE((*page)["tabs"].size() == 3);
  // The player's notes over a type of fighter (NPC §4.5): the profile editor's own commands on a card's row.
  const json& notes = (*page)["tabs"][2]["sections"][0]["blocks"][0];
  CHECK(notes["kind"] == "editor");
  CHECK(notes["topic"] == std::string(kNotesFamily));
  CHECK(notes["editor"]["save"] == "profile.save");
  for (const char* c : {"allow.save", "allow.reset"}) {
    CAPTURE(c);
    CHECK(std::find(pages["commands"].begin(), pages["commands"].end(), c) != pages["commands"].end());
    // Open to a paired device, as every behaviour setting is (D221): nothing here is a key, an address or the player's
    // own writing.
    CHECK(std::find(pages["sensitive_commands"].begin(), pages["sensitive_commands"].end(), c) ==
          pages["sensitive_commands"].end());
  }
  CHECK(pages["topics"].size() <= 128);  // GraceUI refuses a space with more (0.2.141, protocol 1.32)
}

TEST_CASE("types page: the list, a heading a kind, says who speaks and what is the player's") {
  const json list = types_list_body(test::types_fixture("world"));
  REQUIRE(list["rows"].size() == 8);
  CHECK(list["rows"][0]["name"] == "All of them");
  CHECK(list["rows"][1] == json{{"id", "persona.ferryman"}, {"name", "Old Bram"}, {"speaks", "Speaks"},
                                {"yours", "2 set by you"}, {"kind", "Named characters"}});
  CHECK(list["rows"][4]["yours"] == "");  // as shipped: nothing to say
  CHECK(list["rows"][4]["kind"] == "Humanoids");
  CHECK(list["rows"][7]["kind"] == "Others");
  // What a choice here holds for, in one sentence.
  const TypeFacts* f = test::types_fixture("world");
  CHECK(types_member_body(f, "kind.named", false, {})["sentence"] ==
        "What you set here holds for every named character you have not set by itself.");
  CHECK(types_member_body(f, "persona.ferryman", false, {})["sentence"] ==
        "What you set here holds for this character alone. Their profile is on Named NPCs.");
  CHECK(types_member_body(f, "unknown", false, {})["sentence"] ==
        "EldenNet cannot tell who this is, so they never speak, and there is nothing to set.");
  CHECK(list["rows"][5]["speaks"] == "Differs by type");
  CHECK(list["rows"][6]["speaks"] == "Silent");
  CHECK(list["rows"][7]["speaks"] == "Never");
  TypeFacts quiet = *test::types_fixture("title");
  quiet.rows[4].voiced = false;
  CHECK(types_list_body(&quiet)["rows"][4]["speaks"] == "No lines yet");
  CHECK(types_list_body(nullptr)["rows"].empty());
}

TEST_CASE("types page: a document's fields: set here, or what each inherits and from where") {
  const TypeFacts* f = test::types_fixture("world");
  const json own = types_member_body(f, "persona.ferryman", false, {});
  CHECK(own["target"] == "persona.ferryman");
  CHECK(own["state"]["word"] == "Yours");
  CHECK(own["state"]["line"] == "2 choices of yours.");
  const json combat = field_of(own, "combat");
  CHECK(combat["value"] == "off");
  CHECK(combat["reference"] == "On");
  CHECK(combat["reference_label"] == "As shipped");
  CHECK(combat["nullable"] == true);
  CHECK(field_of(own, "news")["value"].is_null());
  const json warden = types_member_body(f, "card.river_warden", false, {});
  CHECK(warden["state"]["word"] == "As shipped");
  CHECK(field_of(warden, "greet_player")["reference"] == "Off");
  CHECK(field_of(warden, "greet_player")["reference_label"] == "From Humanoid, every type");
  CHECK(field_of(warden, "news").is_null());  // a named character's alone
  CHECK(field_of(types_member_body(f, "kind.summon", false, {}), "dialogue")["reference"] == "Differs by type");
  // Silent: all but speech itself is held, and says why.
  const json spirit = types_member_body(f, "summon.spirit", false, {});
  CHECK_FALSE(field_of(spirit, "dialogue").contains("locked"));
  CHECK(field_of(spirit, "combat")["locked"] == "no effect while they do not speak at all.");
  // A later version's, locked with the reason whoever it is.
  CHECK(field_of(own, "gestures")["locked"] == "for a later version: in this one, they only speak.");
  CHECK(field_of(spirit, "tts")["locked"] == "for a later version: this one has no spoken voices.");
  // The moments, by the words Behaviour > Reactions has for them; one switched off for everybody says so.
  const json moments = types_member_body(f, "persona.ferryman", true, {"low_hp"});
  CHECK(moments["fields"].size() == 6);
  CHECK(field_of(moments, "reactions.engaged")["value"] == "off");
  CHECK_FALSE(field_of(moments, "reactions.engaged")["label"].get<std::string>().empty());
  CHECK(field_of(moments, "reactions.low_hp")["help"] ==
        "Off for everyone on Behaviour › Reactions, whatever is set here.");
  CHECK_FALSE(field_of(moments, "reactions.answer").contains("help"));
  // Somebody EldenNet cannot tell: a profile with nothing to set; an unknown key, nothing.
  CHECK(types_member_body(f, "unknown", false, {})["fields"].empty());
  CHECK(types_member_body(f, "unknown", true, {}).empty());
  CHECK(types_member_body(f, "persona.nobody", false, {}).empty());
  CHECK(types_member_body(nullptr, "unknown", false, {}).empty());
}

TEST_CASE("types page: every reaction of the core's has its words on Behaviour > Reactions") {
  TypeFacts f = *test::types_fixture("title");
  const json described = json::parse(settings_description());
  std::size_t n = 0;
  f.rows[1].reactions.clear();
  for (const json& s : described["settings"]) {
    const std::string key = s["key"];
    if (key.rfind("reactions.", 0) != 0 || !key.ends_with(".on")) continue;
    f.rows[1].reactions.push_back(TypeValue{key.substr(10, key.size() - 13), std::nullopt, true, ""});
    ++n;
  }
  CHECK(n == 20);
  CHECK(types_member_body(&f, "persona.ferryman", true, {})["fields"].size() == n);
}

TEST_CASE("types page: a save hands the DLL the row's whole set; a stale, unknown or malformed one is refused") {
  Space s;
  SpaceFacts f;
  f.types = test::types_fixture("world");
  const json doc = s.body("types/persona.ferryman", f);
  CHECK(send(s, f, "allow.save", {{"target", "persona.ferryman"}, {"rev", doc["rev"]},
                                  {"doc", {{"news", "off"}, {"combat", nullptr}}}}) == "ok");
  auto changes = s.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].key == "allow.persona:ferryman");
  CHECK(changes[0].value == json{{"news", false}, {"reactions", {{"engaged", false}}}});  // the other document's kept
  for (const auto& [args, code] : std::vector<std::pair<json, std::string>>{
           {{{"target", "persona.ferryman"}, {"rev", 1}, {"doc", {{"news", "off"}}}}, "conflict"},
           {{{"target", "persona.nobody"}, {"rev", doc["rev"]}, {"doc", json::object()}}, "invalid_value"},
           {{{"target", "persona.ferryman"}, {"rev", doc["rev"]}, {"doc", {{"news", "maybe"}}}}, "invalid_value"},
           {{{"target", "persona.ferryman"}, {"rev", doc["rev"]}, {"doc", {{"actions", "on"}}}}, "invalid_value"},
           {{{"target", "persona.ferryman"}, {"rev", doc["rev"]}, {"doc", {{"reactions.combat", "on"}}}},
            "invalid_value"},
           {{{"target", "unknown"}, {"rev", 1}, {"doc", json::object()}}, "not_now"},
           {{{"target", 4}}, "invalid_value"}}) {
    CAPTURE(args.dump());
    CHECK(send(s, f, "allow.save", args) == code);
  }
  CHECK(send(s, f, "allow.reset", {{"target", "persona.ferryman"}, {"all", true}}) == "confirm_required");
  CHECK(send(s, f, "allow.reset", {{"target", "persona.weaver"}, {"confirm", true}}) == "not_now");
  CHECK(s.take_changes().empty());
  CHECK(send(s, f, "allow.reset", {{"target", "persona.ferryman"}, {"all", true}, {"confirm", true}}) == "ok");
  changes = s.take_changes();
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].value == json::object());
}
