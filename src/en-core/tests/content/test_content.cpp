// The content pack (content.hpp; NPC §2.1, §3.1, §3.2; DESIGN §11.4): the shipped test persona, the overrides, the
// resolved record, and the errors, which name the file, the line and the key and never quote a value. Every persona
// written here is invented.
#include <doctest.h>

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/prompt.hpp"  // kRecordFields
#include "../test_files.hpp"

using namespace en::core;
using namespace en::core::test;

namespace {

constexpr const char* kIndex = R"toml(schema = 1
[[persona]]
id = "wren"
file = "personas/wren.toml"
npc_params = [ { param = 4100, form = "default" } ]
)toml";

// An invented persona with two stages: the base, and one behind a flag v0.1's predicates cannot read yet.
constexpr const char* kWren = R"toml(id = "wren"
schema = 1
drafted = "hand"
review = "ci"
display_name_fallback = "Wren"
register = "colloquial"
pronouns = "she"
deflections = ["Not today.", "Ask the wind.", "That is mine to keep."]
[voice]
openers = ["So,", "Well,"]
tics = [ { text = "Mark my words.", max_per_conversation = 2 } ]
[[stages]]
id = "base"
when = "true"
road = "You mend nets by the ford."
at = "limgrave"
state = "awake"
where = "at the ford"
forbid = ["where the boats went"]
[[stages]]
id = "later"
when = "runes >= 2"
gist = "You have met before."
state = "asleep"
)toml";

std::vector<ContentFile> pack_of(const char* index, const char* persona) {
  return {ContentFile{"identity/personas.toml", index, ContentOrigin::Shipped},
          ContentFile{"personas/wren.toml", persona, ContentOrigin::Shipped}};
}

std::vector<ContentError> errors_of(const char* index, const char* persona) {
  const auto files = pack_of(index, persona);
  auto pack = load_content(files);
  REQUIRE_FALSE(pack.has_value());
  return pack.error();
}

bool has(const std::vector<ContentError>& errors, const std::string& fragment) {
  return std::any_of(errors.begin(), errors.end(),
                     [&](const ContentError& e) { return describe(e).find(fragment) != std::string::npos; });
}

std::string with(std::string text, const std::string& from, const std::string& to) {
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

// Every row of a shipped character is one whose name the owner's game showed to be theirs (S14.1.b): verified, with the
// name's id beside it, so a row the game gives to another name is seen at the resolve.
void check_bound(const PersonaRow& row) {
  CHECK_FALSE(row.npc_params.empty());
  for (const NpcParamRow& r : row.npc_params) {
    CAPTURE(r.param);
    CHECK(r.verified);
    CHECK(r.expect_name_id != 0);
  }
}

}  // namespace

TEST_CASE("the shipped pack loads: the pilot with its rows, and the test persona, test_only, with its typed fields") {
  const auto files = builtin_content();
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  REQUIRE(persona_rows(pack->rows) == 44);  // Kalé, forty-two drafts (S14.1.b) and the test persona
  const PersonaRow* keeper = pack->row("lantern_keeper");
  REQUIRE(keeper != nullptr);
  CHECK(keeper->test_only);
  CHECK(keeper->npc_params.empty());
  // The pilot (NPC §2.1, §3.4): his NpcParam rows, and his flag block, a lead until S6.
  const PersonaRow* kale = pack->row("kale");
  REQUIRE(kale != nullptr);
  CHECK_FALSE(kale->test_only);
  check_bound(*kale);
  CHECK(kale->npc_params[0].param == 32000000);
  CHECK(kale->entity_ids.empty());
  REQUIRE(kale->flag_block.has_value());
  CHECK(kale->flag_block->alias == "kale");
  CHECK_FALSE(kale->flag_block->verified);
  const Persona* p = pack->persona("lantern_keeper");
  REQUIRE(p != nullptr);
  CHECK(p->display_name_fallback == "Lantern-Keeper");
  CHECK(p->title.empty());  // neither the test persona nor the pilot has a title (O196)
  CHECK(pack->persona("kale")->title.empty());
  CHECK(p->reg == Register::Formal);
  CHECK(p->reply_words_max == 30);
  CHECK(p->openers == std::vector<std::string>{"Hm."});
  CHECK(p->deflections.size() == 3);
  REQUIRE(p->tics.size() == 1);
  CHECK(p->tics[0].max_per_conversation == 1);
  REQUIRE(p->stages.size() == 1);
  CHECK(p->stages[0].when == "true");
  CHECK(p->state_at(0) == Conscious::Awake);
  CHECK(p->approach_at(0) == Approach::None);
  CHECK(p->chat_at(0) == ChatMode::Allowed);
  CHECK(p->forbid_at(0) == std::vector<std::string>{"what lies at the end of the road"});
  CHECK(pack->hash != 0);
}

TEST_CASE("Boc, a draft (S14.1.b): his persona loads with the shipped content, bound by rows of two names") {
  const auto files = builtin_content();
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const PersonaRow* row = pack->row("boc");
  REQUIRE(row != nullptr);
  CHECK(row->enabled);
  CHECK_FALSE(row->test_only);
  check_bound(*row);
  std::set<std::uint32_t> names;
  for (const NpcParamRow& r : row->npc_params) names.insert(r.expect_name_id);
  CHECK(names.size() == 2);  // before and after his change of trade
  CHECK(row->entity_ids.empty());
  REQUIRE(row->flag_block.has_value());  // his block came with his stage track (S14.1.c), a lead
  CHECK(row->flag_block->alias == "boc");
  CHECK(row->flag_block->base == 3940);
  CHECK_FALSE(row->flag_block->verified);
  const Persona* boc = pack->persona("boc");
  REQUIRE(boc != nullptr);
  CHECK(boc->display_name_fallback == "Boc");
  CHECK(boc->title == "the Seamster");  // O196: his title, kept apart from his name
  CHECK(boc->reg == Register::Colloquial);
  // His track (S14.1.c): the base stage, then the beating, his service and the four later steps (the last by A4).
  REQUIRE(boc->stages.size() == 8);
  CHECK(boc->stages[0].when == "true");
  CHECK(boc->state_at(0) == Conscious::Awake);
  std::vector<std::string> ids;
  for (const PersonaStage& st : boc->stages) ids.push_back(st.id);
  CHECK(ids == std::vector<std::string>{"hiding", "collapsed", "things_back", "attendant", "gold_needle", "told_beautiful",
                                        "reborn", "at_queens_door"});
  CHECK(boc->state_at(1) == Conscious::Unknown);  // whether he can talk in the cave is owed (NPC §3.6)
  CHECK(boc->state_at(2) == Conscious::Awake);    // and his things given back set it again
  for (std::size_t i = 1; i < boc->stages.size(); ++i) CHECK_MESSAGE(boc->stages[i].shows, boc->stages[i].id);
  // The title reaches the record the renderer reads; the name never does (the game's, or the fallback, is passed).
  const nlohmann::json r = boc->resolved(0);
  CHECK(r["title"] == "the Seamster");
  CHECK_FALSE(r.contains("display_name_fallback"));
}

TEST_CASE("NPC §3.1: every shipped persona holds 3 to 8 subjects and 2 to 6 stirs (Lore's P32 §3)") {
  const auto files = builtin_content();
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  std::size_t shipped = 0;
  for (const Persona& p : pack->personas) {
    const PersonaRow* row = pack->row(p.id);
    REQUIRE(row != nullptr);
    if (row->test_only || row->character) continue;
    ++shipped;
    CAPTURE(p.id);
    const auto size = [&](const char* key) { return p.record.contains(key) ? p.record[key].size() : std::size_t{0}; };
    CHECK(size("subjects") >= 3);
    CHECK(size("subjects") <= 8);
    CHECK(size("stirs") >= 2);
    CHECK(size("stirs") <= 6);
  }
  CHECK(shipped >= 40);
}

TEST_CASE("Twenty-two drafts after Boc (S14.1.b): their rows, and F1's fields and tags on every persona") {
  const auto files = builtin_content();
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  for (const char* id : {"alexander", "blaidd", "patches", "varre", "yura", "roderika", "gostoc", "rogier",
                         "nepheli_loux", "kenneth_haight", "bernahl", "irina", "edgar", "melina", "ranni", "d",
                         "sellen", "fia", "hewg", "enia", "gideon_ofnir", "corhyn"}) {
    CAPTURE(id);
    const PersonaRow* row = pack->row(id);
    REQUIRE(row != nullptr);
    CHECK(row->enabled);
    CHECK_FALSE(row->test_only);
    check_bound(*row);
    const Persona* p = pack->persona(id);
    REQUIRE(p != nullptr);
    REQUIRE(!p->stages.empty());
    CHECK(p->stages[0].when == "true");
    // P2's four have their tracks and flag blocks since S14.1.c's first batch; the road of the dead and the Hold's
    // four their tracks since the second, the castle and the headland's four since the third, the sorceress since the
    // fourth, the storm-hill knight since the fifth, the rot country's three since the sixth, the smith, the reader and
    // the jars' child since the seventh, the royal house's smith and the hunter since the eighth, and the witch and
    // the guide since the ninth, with no block (every step a lead at id 0, or a world stage, a rune count or a region
    // reached); the others wait for theirs.
    const std::string_view v(id);
    const bool blocked = v == "alexander" || v == "blaidd" || v == "patches" || v == "varre";
    const bool tracked = blocked || v == "rogier" || v == "d" || v == "fia" || v == "roderika" || v == "nepheli_loux" ||
                         v == "gideon_ofnir" || v == "corhyn" || v == "gostoc" || v == "kenneth_haight" ||
                         v == "irina" || v == "edgar" || v == "sellen" || v == "bernahl" || v == "boggart" ||
                         v == "gowry" || v == "millicent" || v == "hewg" || v == "enia" || v == "jar_bairn" ||
                         v == "iji" || v == "yura" || v == "melina" || v == "ranni";
    CHECK(row->flag_block.has_value() == blocked);
    CHECK((p->stages.size() > 1) == tracked);
  }
  // Their tracks, in file order (NPC §3.6, as tracks.md §9 corrects it).
  const auto ids = [&](const char* id) {
    std::vector<std::string> out;
    for (const PersonaStage& st : pack->persona(id)->stages) out.push_back(st.id);
    return out;
  };
  CHECK(ids("alexander") == std::vector<std::string>{"stuck", "tunnel", "after_fall", "festival", "after_festival",
                                                      "stuck_again", "lava", "duel"});
  CHECK(ids("blaidd") == std::vector<std::string>{"mistwood", "after_darriwil", "sworn", "searching",
                                                   "awaiting_festival", "general_fallen", "after_star", "imprisoned",
                                                   "let_out", "mad"});
  CHECK(ids("patches") == std::vector<std::string>{"cave", "lake", "cliff_kick", "manor_reunion", "manor_gift", "wounded",
                                                    "last_shop"});
  CHECK(ids("varre") == std::vector<std::string>{"first_step", "after_stormveil", "roundtable", "after_rune", "rose_church",
                                                  "trials", "last_trial", "knighted", "maze_fight", "maze_beaten"});
  // The road of the dead (tracks.md §10, with §21's `named` and `counsel`).
  CHECK(ids("rogier") == std::vector<std::string>{"in_the_chapel", "hold", "mark_sought", "named", "counsel", "sleeping",
                                                   "asleep"});
  CHECK(ids("d") == std::vector<std::string>{"by_the_village", "hold", "way_marked", "comrade", "dead"});
  CHECK(ids("fia") == std::vector<std::string>{"at_the_hold", "clue", "dagger_given", "farewell", "at_the_roots", "asleep"});
  // The Hold's four (tracks.md §11).
  CHECK(ids("roderika") == std::vector<std::string>{"in_the_shack", "hold_idle", "tuner", "tree_burning", "failing_hold"});
  CHECK(ids("nepheli_loux") == std::vector<std::string>{"in_the_castle", "hold_after_castle", "village", "heartsick", "restored",
                                                         "lord_of_castle"});
  CHECK(ids("gideon_ofnir") == std::vector<std::string>{"at_the_hold", "first_rune", "ambush_excused", "daughter_cast_out",
                                                         "capital_reached", "hall_lost", "bars_the_way"});
  CHECK(ids("corhyn") == std::vector<std::string>{"at_the_hold", "seeking", "found", "capital", "riddle_answered", "snow",
                                                   "in_the_ash", "lost"});
  // The castle and the headland, and the blind traveller (tracks.md §12).
  CHECK(ids("gostoc") == std::vector<std::string>{"at_the_gate", "caught", "trading", "lord_dead", "new_court"});
  CHECK(ids("kenneth_haight") == std::vector<std::string>{"atop_the_ruin", "fort_retaken", "at_fort", "new_court"});
  CHECK(ids("irina") == std::vector<std::string>{"by_the_road", "letter_taken"});
  CHECK(ids("edgar") == std::vector<std::string>{"at_his_post", "letter_read", "released", "bereaved", "revenger",
                                                  "dead"});
  CHECK(ids("hyetta") == std::vector<std::string>{"by_the_cliffs", "following", "told", "another_fruit", "at_the_door",
                                                   "maiden"});
  // The two who cannot see, and no other.
  std::vector<std::string> blind;
  for (const Persona& p : pack->personas) {
    if (!p.sees()) blind.push_back(p.id);
  }
  std::sort(blind.begin(), blind.end());
  CHECK(blind == std::vector<std::string>{"hyetta", "irina"});
  // The academy's people (tracks.md §13 and §21); the tortoise has no stages.
  CHECK(ids("sellen") == std::vector<std::string>{"in_the_cellar", "first_master", "true_body", "stone_given", "new_body",
                                                   "at_the_library", "took_academy", "ruined", "dead"});
  CHECK(ids("thops") == std::vector<std::string>{"in_the_church", "key_given", "dead"});
  // The Manor's people (tracks.md §14).
  CHECK(ids("rya") == std::vector<std::string>{"on_the_lake", "invited", "on_plateau", "at_home", "true_shape",
                                                "hidden_way", "asks_death", "asleep", "forgotten", "dead"});
  CHECK(ids("diallos") == std::vector<std::string>{"at_the_hold", "found_her", "learned", "joined", "jar_keeper",
                                                    "dying", "dead"});
  CHECK(ids("bernahl") == std::vector<std::string>{"in_the_shack", "at_manor", "hunt_offered", "hunt_done",
                                                    "lord_fallen", "invades", "dead"});
  // The lake's cook and the rot country's two (tracks.md §15).
  CHECK(ids("boggart") == std::vector<std::string>{"in_the_shack", "prawn_seller", "at_moat", "dying"});
  CHECK(ids("gowry") == std::vector<std::string>{"in_the_shack", "needle_mended", "girl_healed", "back_trading",
                                                  "weeping", "bereft"});
  CHECK(ids("millicent") == std::vector<std::string>{"in_the_church", "healed", "at_the_shack", "on_plateau", "armed",
                                                      "windmill", "snows", "at_the_tree", "after_sisters"});
  // The smith, the reader and the jars' child (tracks.md §16).
  CHECK(ids("hewg") == std::vector<std::string>{"at_the_forge", "task_named", "unbound", "forgetting"});
  CHECK(ids("enia") == std::vector<std::string>{"at_the_hold", "second_rune", "refused", "waiting", "death_loosed"});
  CHECK(ids("jar_bairn") == std::vector<std::string>{"in_the_village", "asked", "asleep", "keeper_come", "raided",
                                                      "after_raid", "setting_out"});
  // The royal house's smith and the hunter (tracks.md §17); the voice in the hunter's body waits for its own file.
  CHECK(ids("iji") == std::vector<std::string>{"at_the_anvil", "sent_by_wolf", "in_service", "wolf_gaoled",
                                                "told_of_death"});
  CHECK(ids("yura") == std::vector<std::string>{"by_the_lake", "dragon_dead", "after_gully", "near_academy", "at_gate", "dying"});
  // The witch and the guide (tracks.md §26): thirteen stages, the most a file has held (WHY§1230).
  CHECK(ids("ranni") == std::vector<std::string>{"church_by_night", "in_tower", "sent_away", "in_service",
                                                  "star_fallen", "asleep", "drugged", "gone_ahead", "body_seen", "doll",
                                                  "past_told", "shadow_dead", "pledged"});
  CHECK(ids("melina") == std::vector<std::string>{"at_grace", "accord", "hold_shown", "plateau_told", "parted",
                                                   "door_refused", "own_choice", "at_forge", "forsaken", "burnt"});
  // The voice in the hunter's body (tracks.md §26): a file of its own, of one stage, the hunter's talk code as
  // metadata only (WHY§1234); since sheet R2 a second stage, the capital's king fallen, for his argument alone.
  CHECK(ids("shabriri") == std::vector<std::string>{"taken", "past_capital"});
  REQUIRE(pack->row("shabriri") != nullptr);
  CHECK(pack->row("shabriri")->talk_code == pack->row("yura")->talk_code);
  // The great foes whose name is their bar's: the bodies that say their lines are named for their recordings (O270), and
  // nobody is recognised by them.
  for (const char* id : {"margit", "godrick", "rykard", "morgott", "mohg", "malenia", "maliketh", "godfrey"}) {
    CAPTURE(id);
    REQUIRE(pack->row(id) != nullptr);
    CHECK_FALSE(pack->row(id)->voice_rows.empty());
    for (const std::uint32_t row : pack->row(id)->voice_rows) {
      for (const NpcParamRow& bound : pack->row(id)->npc_params) CHECK(bound.param != row);
    }
  }
  CHECK(pack->row("yura")->voice_rows.empty());
  // One body, two names: no row is in both.
  check_bound(*pack->row("shabriri"));
  for (const NpcParamRow& a : pack->row("shabriri")->npc_params) {
    for (const NpcParamRow& b : pack->row("yura")->npc_params) {
      CHECK(a.param != b.param);
      CHECK(a.expect_name_id != b.expect_name_id);
    }
  }
  CHECK(pack->persona("alexander")->title == "Iron Fist");
  CHECK(pack->persona("varre")->title == "White Mask");
  CHECK(pack->persona("blaidd")->title.empty());
  CHECK(pack->persona("patches")->title.empty());
  // Part 34's nine: a title only where our notes hold one (O196; WHY§975).
  CHECK(pack->persona("gostoc")->title == "Gatekeeper");
  CHECK(pack->persona("edgar")->title == "Castellan");
  for (const char* id : {"yura", "roderika", "rogier", "nepheli_loux", "kenneth_haight", "bernahl", "irina"}) {
    CAPTURE(id);
    CHECK(pack->persona(id)->title.empty());
  }
  // Part 38's nine: the same rule. The witch's title is the one her first meeting's name carries (ER04 §7), and her
  // display name is the name she gives there (ER04 §1); the teacher of prayers gives his own there too (B73).
  CHECK(pack->persona("ranni")->title == "Witch");
  CHECK(pack->persona("ranni")->display_name_fallback == "Renna");
  CHECK(pack->persona("gideon_ofnir")->title == "the All-Knowing");
  CHECK(pack->persona("corhyn")->display_name_fallback == "Corhyn");
  for (const char* id : {"melina", "d", "sellen", "fia", "hewg", "enia", "corhyn"}) {
    CAPTURE(id);
    CHECK(pack->persona(id)->title.empty());
  }
  // O193: every shipped persona has what it is and whom it serves (Lore's F1, verbatim), and its tags; a hidden
  // loyalty's tag stays empty for good.
  using Tags = std::map<std::string, std::string, std::less<>>;
  const std::vector<std::pair<std::string, Tags>> tags = {
      {"kale", {{"race", "human"}, {"faction", "merchants"}}},
      {"boc", {{"race", "demi_human"}}},
      {"lantern_keeper", {{"race", "human"}}},
      {"alexander", {{"race", "living_jar"}}},
      {"blaidd", {{"race", "half_wolf"}}},
      {"patches", {{"race", "human"}}},
      {"varre", {{"race", "human"}}},
      {"yura", {{"race", "human"}}},
      {"roderika", {{"race", "human"}}},
      {"gostoc", {{"race", "human"}, {"faction", "castle_garrison"}}},  // what he claims to be (WHY§975)
      {"rogier", {{"race", "human"}}},
      {"nepheli_loux", {{"race", "human"}}},
      {"kenneth_haight", {{"race", "human"}}},
      {"bernahl", {{"race", "human"}}},
      {"irina", {{"race", "human"}}},
      {"edgar", {{"race", "human"}}},
      {"melina", {{"race", "human"}}},
      {"ranni", Tags{}},  // no race tag until her stage and her row are read (WHY§975)
      {"d", {{"race", "human"}, {"faction", "golden_order"}}},
      {"sellen", {{"race", "human"}}},
      {"fia", {{"race", "human"}}},
      {"hewg", Tags{}},  // no race tag until S1's rows bear one out
      {"enia", {{"race", "human"}, {"faction", "two_fingers"}}},
      {"gideon_ofnir", {{"race", "human"}, {"faction", "roundtable"}}},
      {"corhyn", {{"race", "human"}, {"faction", "golden_order"}}},
      {"shabriri", Tags{}},  // §26 gives none
  };
  for (const auto& [id, want] : tags) {
    CAPTURE(id);
    const Persona* p = pack->persona(id);
    REQUIRE(p != nullptr);
    CHECK(p->tags == want);
    const nlohmann::json r = p->resolved(0);
    CHECK_FALSE(r["public"].value("what_they_are", std::string()).empty());
    CHECK_FALSE(r["private"].value("allegiance", std::string()).empty());
  }
}

TEST_CASE("O196: a title is optional, text of 48 characters at most, and held apart from the name") {
  // No title: none, and the record has none.
  {
    const auto files = pack_of(kIndex, kWren);
    auto pack = load_content(files);
    REQUIRE(pack.has_value());
    CHECK(pack->personas.at(0).title.empty());
    CHECK_FALSE(pack->personas.at(0).resolved(0).contains("title"));
  }
  // A title: the persona's own, beside the name, and in the resolved record.
  {
    const std::string titled = with(kWren, "display_name_fallback = \"Wren\"",
                                    "display_name_fallback = \"Wren\"\ntitle = \"of the Low Ford\"");
    const auto files = pack_of(kIndex, titled.c_str());
    auto pack = load_content(files);
    REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : describe(pack.error().front())));
    const Persona& p = pack->personas.at(0);
    CHECK(p.display_name_fallback == "Wren");
    CHECK(p.title == "of the Low Ford");
    CHECK(p.resolved(0)["title"] == "of the Low Ford");
  }
  // Too long, or not text: refused, naming the key and never the value.
  {
    const std::string long_title = with(kWren, "display_name_fallback = \"Wren\"",
                                        "display_name_fallback = \"Wren\"\ntitle = \"" + std::string(49, 'w') + "\"");
    const auto errors = errors_of(kIndex, long_title.c_str());
    CHECK(has(errors, "title"));
    for (const ContentError& e : errors) CHECK(describe(e).find(std::string(49, 'w')) == std::string::npos);
    const std::string number =
        with(kWren, "display_name_fallback = \"Wren\"", "display_name_fallback = \"Wren\"\ntitle = 7");
    CHECK(has(errors_of(kIndex, number.c_str()), "title"));
  }
}

TEST_CASE("O193: what it is and whom it serves, the cards' two fields with their caps; tags in words, code only") {
  // Both fields and both tags: read, the fields into the record, the tags kept apart from it.
  const std::string tagged = with(kWren, "display_name_fallback = \"Wren\"",
                                  "display_name_fallback = \"Wren\"\n"
                                  "tags = { race = \"human\", faction = \"ford_folk\" }");
  const std::string full = with(tagged, "[voice]\n",
                                "[public]\nwhat_they_are = \"A river woman who mends nets.\"\n"
                                "[private]\nallegiance = \"the ford and its folk\"\n[voice]\n");
  {
    const auto files = pack_of(kIndex, full.c_str());
    auto pack = load_content(files);
    REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : describe(pack.error().front())));
    const Persona& p = pack->personas.at(0);
    CHECK(p.tags.size() == 2);
    CHECK(p.resolved(0)["public"]["what_they_are"] == "A river woman who mends nets.");
    CHECK(p.resolved(0)["private"]["allegiance"] == "the ford and its folk");
    CHECK_FALSE(p.resolved(0).contains("tags"));
  }
  // The cards' caps: 30 words and 20 words.
  std::string words31 = "A river woman";
  for (int i = 0; i < 28; ++i) words31 += " net";
  CHECK(has(errors_of(kIndex, with(full, "A river woman who mends nets.", words31).c_str()), "public.what_they_are"));
  std::string words21 = "the ford";
  for (int i = 0; i < 19; ++i) words21 += " ford";
  CHECK(has(errors_of(kIndex, with(full, "the ford and its folk", words21).c_str()), "private.allegiance"));
  // A tag is a word, of race or faction only; the error never quotes the value.
  const auto spaced = errors_of(kIndex, with(full, "\"ford_folk\"", "\"Ford Folk\"").c_str());
  CHECK(has(spaced, "tags.faction"));
  for (const ContentError& e : spaced) CHECK(describe(e).find("Ford Folk") == std::string::npos);
  CHECK(has(errors_of(kIndex, with(full, "race = \"human\"", "creed = \"human\"").c_str()), "tags"));
}

TEST_CASE("the resolved record holds what may be rendered, and none of what never is") {
  const auto files = builtin_content();
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const nlohmann::json r = pack->persona("lantern_keeper")->resolved(0);
  CHECK(r["public"]["role"] == "keeper of the crossroads lamp");
  CHECK(r["voice"]["openers"][0] == "Hm.");
  for (const char* never : {"id", "stages", "seed", "deflections", "knowledge", "subjects", "stirs"}) {
    CAPTURE(never);
    CHECK_FALSE(r.contains(never));  // the seed and deflections are shown directly, never prompted
  }
  REQUIRE(r.contains("stage"));
  const nlohmann::json& s = r["stage"];
  CHECK(s["where"] == "beside the lamp at the crossroads");
  CHECK(s["road"].get<std::string>().rfind("You tend one lamp", 0) == 0);
  for (const char* never : {"id", "at", "forbid", "when", "beckon", "beckon_src", "approach", "state", "chat",
                           "journey", "journey_title", "journey_on", "journey_fell"}) {
    CAPTURE(never);
    CHECK_FALSE(s.contains(never));
  }
  CHECK(r.dump().find("end of the road") == std::string::npos);  // the forbid topic is nowhere
}

namespace {

// Every leaf's dotted path (a list is a leaf), in the record's order.
void leaves(const nlohmann::json& j, const std::string& at, std::vector<std::string>& out) {
  if (!j.is_object()) {
    out.push_back(at);
    return;
  }
  for (const auto& [k, v] : j.items()) leaves(v, at.empty() ? k : at + "." + k, out);
}

}  // namespace

TEST_CASE("the resolved record is exactly what the renderer reads: kRecordFields, the file's own values") {
  // An invented record with every field the dialogue prompt reads, and fields it does not (O193's tags among them).
  constexpr const char* kFull = R"toml(id = "wren"
schema = 1
drafted = "hand"
review = "ci"
display_name_fallback = "Wren"
title = "of the Low Ford"
register = "colloquial"
reply_words_max = 25
address_forms = ["friend"]
pronouns = "she"
instructions = "Speak of the ford and the nets, and of little else, whoever asks, and keep it short."
deflections = ["Not today.", "Ask the wind.", "That is mine to keep."]
subjects = ["the ford"]
young = true
does = ["lend"]
tags = { race = "human", faction = "ford_folk" }
[public]
summary = "A net-mender at the ford."
appearance = "A small woman with tar on her hands."
role = "net-mender"
what_they_are = "A river woman who mends the ferry's nets."
[private]
personality = "Quick and wary."
honesty = "guarded: says little of the ferry"
claims = "Says the ford was hers first."
seeks = ["a dry spring"]
ties = ["The ferryman: an old quarrel"]
allegiance = "the ford and its folk"
[voice]
cadence = "Short, quick sentences."
diction = "River words."
style = "Short words, a pause, and the river in each of them."
examples = ["The ford is high.", "Mind the third stone."]
deflection = "Changes the subject to the weather."
openers = ["So,"]
tics = [ { text = "Mark my words.", max_per_conversation = 2 } ]
[[stages]]
id = "base"
when = "true"
identity = "You are Wren, who mends nets."
road = "You mend nets by the ford."
at = "limgrave"
state = "awake"
where = "at the ford"
mood = "busy"
gist = "You have not met."
forbid = ["where the boats went"]
[[stages]]
id = "later"
when = "runes >= 2"
gist = "You have met before."
)toml";
  const auto files = pack_of(kIndex, kFull);
  auto pack = load_content(files);
  REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : describe(pack.error().front())));
  const Persona& p = pack->personas.at(0);
  std::vector<std::string> got;
  leaves(p.resolved(1), "", got);
  std::vector<std::string> want(kRecordFields.begin(), kRecordFields.end());
  want.erase(std::remove_if(want.begin(), want.end(),
                            [](const std::string& f) { return f == "stage.identity" || f == "stage.where" ||
                                                              f == "stage.mood" || f == "private.ground"; }),
             want.end());  // the base stage's own, never inherited; and a character's `home` (test_character.cpp)
  std::sort(got.begin(), got.end());
  std::sort(want.begin(), want.end());
  CHECK(got == want);
  // O193's tags are read and kept, never rendered: no prompt reads them.
  CHECK(p.tags.at("race") == "human");
  CHECK(p.tags.at("faction") == "ford_folk");
  CHECK_FALSE(p.resolved(1).contains("tags"));
  CHECK(p.resolved(1)["stage"]["road"] == "You mend nets by the ford.");  // inherited
  got.clear();
  leaves(p.resolved(0), "", got);
  CHECK(std::find(got.begin(), got.end(), "stage.identity") != got.end());
}

TEST_CASE("M3: the four keys proposal 0006 moved are refused, each with where its content went") {
  // What an NPC knows left the persona file for knowledge/npcs/<id>.toml: the old keys name it, and nothing of a
  // value is quoted.
  struct Row {
    const char* from;
    const char* to;
    const char* words;
  };
  const std::vector<Row> rows = {
      {"[[stages]]\nid = \"base\"", "[knowledge]\nalways = [\"kb.test.ford\"]\n[[stages]]\nid = \"base\"",
       "knowledge: is no key of a persona file since proposal 0006: what the NPC knows is its knowledge file's segments "
       "and links (knowledge/npcs/<id>.toml)"},
      {"[[stages]]\nid = \"base\"",
       "[[awareness.tie]]\nitem = \"w:castle_fallen\"\n[[stages]]\nid = \"base\"",
       "awareness.tie: is no key of a persona file since proposal 0006: a tie is a segment of block \"news\" in the NPC's "
       "knowledge file (knowledge/npcs/<id>.toml)"},
      {"gist = \"You have met before.\"", "gist = \"You have met before.\"\nknows = [\"w:castle_fallen\"]",
       "stages[1].knows: is no key of a stage since proposal 0006: write a segment of block \"news\" with by = \"own\", "
       "opened by since('<stage>'), in the NPC's knowledge file (knowledge/npcs/<id>.toml)"},
      {"gist = \"You have met before.\"", "gist = \"You have met before.\"\nunlock = { text = \"You owe a favour now.\" }",
       "stages[1].unlock: is no key of a stage since proposal 0006: write a segment of block \"self\", opened by "
       "since('<stage>'), in the NPC's knowledge file (knowledge/npcs/<id>.toml)"},
  };
  for (const Row& r : rows) {
    std::string text = kWren;
    const auto at = text.find(r.from);
    REQUIRE_MESSAGE(at != std::string::npos, r.from);
    text.replace(at, std::string_view(r.from).size(), r.to);
    const auto pack = load_content(pack_of(kIndex, text.c_str()));
    REQUIRE_MESSAGE(!pack.has_value(), r.words);
    std::string all;
    for (const ContentError& e : pack.error()) all += describe(e) + "\n";
    CAPTURE(all);
    CHECK(all.find(r.words) != std::string::npos);
    CHECK(all.find("kb.test.ford") == std::string::npos);
    CHECK(all.find("favour") == std::string::npos);
  }
}

TEST_CASE("an index row's `boss` (D67) reads false unless set, and must be a boolean") {
  {
    const auto files = pack_of(kIndex, kWren);
    auto pack = load_content(files);
    REQUIRE(pack.has_value());
    REQUIRE(pack->row("wren") != nullptr);
    CHECK_FALSE(pack->row("wren")->boss);
  }
  const std::string boss = with(kIndex, "file = ", "boss = true\nfile = ");
  const auto files = pack_of(boss.c_str(), kWren);
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  CHECK(pack->row("wren")->boss);
  CHECK_FALSE(pack->row("wren")->test_only);  // a key of its own, beside test_only
  const std::string word = with(kIndex, "file = ", "boss = \"yes\"\nfile = ");
  CHECK(has(errors_of(word.c_str(), kWren), "boss"));
}

TEST_CASE("a stage inherits road, at and hears; chat and the rest never") {
  const auto files = pack_of(kIndex, kWren);
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  const nlohmann::json later = p.resolved(1);
  CHECK(later["stage"]["gist"] == "You have met before.");
  CHECK(later["stage"]["road"] == "You mend nets by the ford.");  // inherited
  CHECK_FALSE(later["stage"].contains("where"));  // not inherited
  CHECK(p.state_at(1) == Conscious::Asleep);
  CHECK(p.state_at(0) == Conscious::Awake);
  CHECK(p.approach_at(1) == Approach::Unknown);  // unset reads unknown
  CHECK(p.stages[1].shows);                      // a gist of its own
  CHECK(p.resolved(9)["stage"]["gist"] == "You have met before.");  // past the last: the last
  CHECK(p.forbid_at(1).empty());                   // forbid never inherits
  CHECK(p.origin == ContentOrigin::Shipped);
}

TEST_CASE("a stage met in more than one region: its `where` as the region has it, else the one for any other") {
  const std::string both = "at = \"here\"\nstate = \"awake\"\nwhere = \"at the ford or in the mill\"\n"
                           "where_in = [\n  { region = \"limgrave\", where = \"at the ford\" },\n"
                           "  { region = \"liurnia\", where = \"in the mill\" },\n]";
  const std::string from = "at = \"limgrave\"\nstate = \"awake\"\nwhere = \"at the ford\"";
  const auto files = pack_of(kIndex, with(kWren, from, both).c_str());
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  CHECK(p.resolved(0)["stage"]["where"] == "at the ford or in the mill");
  CHECK(p.resolved(0, true, "limgrave")["stage"]["where"] == "at the ford");
  CHECK(p.resolved(0, true, "liurnia")["stage"]["where"] == "in the mill");
  CHECK(p.resolved(0, true, "caelid")["stage"]["where"] == "at the ford or in the mill");
  CHECK_FALSE(p.resolved(0, true, "limgrave")["stage"].contains("where_in"));
  CHECK_FALSE(p.resolved(1, true, "limgrave")["stage"].contains("where"));  // not inherited, as `where` is not
  // It stands beside a `where`, at a stage met wherever the two are, each region once.
  const auto wrong = [&](const std::string& a, const std::string& b) {
    return errors_of(kIndex, with(kWren, from, with(both, a, b)).c_str());
  };
  CHECK(has(wrong("where = \"at the ford or in the mill\"\n", ""), "stages[0].where_in: needs where"));
  CHECK(has(wrong("at = \"here\"", "at = \"limgrave\""), "stages[0].where_in: the stage stands in one place"));
  CHECK(has(wrong("region = \"liurnia\"", "region = \"limgrave\""), "stages[0].where_in: names a region twice"));
}

TEST_CASE("a stage that lets them talk after a sleep says its state outright (K799.3)") {
  const auto after = [](const char* state, const char* rest) {
    return with(kWren, "state = \"asleep\"\n", "state = \"" + std::string(state) + "\"\n") +
           "[[stages]]\nid = \"last\"\nwhen = \"runes >= 3\"\n" + rest;
  };
  for (const char* state : {"asleep", "senseless"}) {
    CAPTURE(state);
    CHECK(has(errors_of(kIndex, after(state, "gist = \"You have met.\"\n").c_str()),
              "stages[2].state: must be set, since talk is allowed here and the stage before leaves them " + std::string(state)));
    // Said outright, either way; or a stage where nobody talks.
    for (const char* rest : {"state = \"awake\"\n", "state = \"asleep\"\n", "chat = \"refuse\"\nroad = \"You are gone.\"\n",
                             "chat = \"mute\"\nroad = \"You are gone.\"\n"}) {
      CAPTURE(rest);
      const std::string text = after(state, rest);
      CHECK(load_content(pack_of(kIndex, text.c_str())).has_value());
    }
  }
  // Nothing is asked of a stage after one that is awake.
  const std::string awake = after("awake", "gist = \"You have met.\"\n");
  CHECK(load_content(pack_of(kIndex, awake.c_str())).has_value());
}

TEST_CASE("a stage's Journey line and title: read as a pair, a stage of its own, and never in a prompt (S14.3.d)") {
  const std::string journeyed = with(with(kWren, "gist = \"You have met before.\"\n", ""), "state = \"asleep\"",
                                     "state = \"asleep\"\njourney = \"The netmender spoke of the ford.\"\n"
                                     "journey_title = \"By the ford\"");
  const auto files = pack_of(kIndex, journeyed.c_str());
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  CHECK(p.stages[1].journey == "The netmender spoke of the ford.");
  CHECK(p.stages[1].journey_title == "By the ford");
  CHECK(p.stages[1].shows);  // its line alone makes it a stage of its own: never active on an Unknown `when`
  CHECK(p.stages[0].journey.empty());
  const nlohmann::json r = p.resolved(1);
  CHECK(r.dump().find("netmender") == std::string::npos);  // the player's line, never the prompt's
  CHECK_FALSE(r["stage"].contains("journey"));
  CHECK_FALSE(r["stage"].contains("journey_title"));
  // Both or neither.
  const std::string half = with(kWren, "state = \"asleep\"", "state = \"asleep\"\njourney = \"A line.\"");
  CHECK(has(errors_of(kIndex, half.c_str()), "stages[1].journey: needs journey_title, and journey_title needs journey"));
  const std::string title = with(kWren, "state = \"asleep\"", "state = \"asleep\"\njourney_title = \"A title\"");
  CHECK(has(errors_of(kIndex, title.c_str()), "stages[1].journey: needs journey_title"));
  // Their caps: 48 words and 5.
  std::string long_line;
  for (int i = 0; i < 49; ++i) long_line += i == 0 ? "word" : " word";
  const std::string longer = with(kWren, "state = \"asleep\"",
                                  "state = \"asleep\"\njourney = \"" + long_line + "\"\njourney_title = \"A title\"");
  CHECK(has(errors_of(kIndex, longer.c_str()), "stages[1].journey: is longer than 48 words"));
  const std::string wordy = with(kWren, "state = \"asleep\"",
                                 "state = \"asleep\"\njourney = \"A line.\"\njourney_title = \"one two three four five six\"");
  CHECK(has(errors_of(kIndex, wordy.c_str()), "stages[1].journey_title: is longer than 5 words"));
}

TEST_CASE("a stage's own seed lines: kept by the later stages key by key, a stage of its own, never in a prompt") {
  // P21 §3: a greeting written once cannot serve a stage of grief. The base keeps the persona's [seed]; `later` sets its
  // own `greet`, which `after` keeps; `last` sets its own `beckon` alone and keeps `later`'s greeting.
  const std::string seeded = std::string(kWren) +
                             "[stages.seed]\ngreet = [\"Oh. You.\", \"Leave me be.\", \"Not now.\"]\n"
                             "[[stages]]\nid = \"after\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n"
                             "[[stages]]\nid = \"last\"\nwhen = \"runes >= 4\"\n"
                             "[stages.seed]\nbeckon = [\"Over here.\", \"A word.\", \"Wait.\"]\n"
                             "[seed]\ngreet = [\"Well met.\", \"Hello.\", \"Good day.\"]\n"
                             "beckon = [\"Come here.\", \"Stay a moment.\", \"Listen.\"]\n";
  const auto files = pack_of(kIndex, seeded.c_str());
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  using Lines = std::vector<std::string>;
  CHECK(p.seed_at(0, "greet") == Lines{"Well met.", "Hello.", "Good day."});
  CHECK(p.seed_at(1, "greet") == Lines{"Oh. You.", "Leave me be.", "Not now."});
  CHECK(p.seed_at(2, "greet") == Lines{"Oh. You.", "Leave me be.", "Not now."});  // kept
  CHECK(p.seed_at(3, "greet") == Lines{"Oh. You.", "Leave me be.", "Not now."});  // kept past a beckon of its own
  CHECK(p.seed_at(1, "beckon") == Lines{"Come here.", "Stay a moment.", "Listen."});  // key by key
  CHECK(p.seed_at(3, "beckon") == Lines{"Over here.", "A word.", "Wait."});
  CHECK(p.seed_at(9, "beckon") == Lines{"Over here.", "A word.", "Wait."});  // past the last: the last
  CHECK(p.seed_at(1, "idle").empty());
  CHECK_FALSE(p.stages[2].shows);
  CHECK(p.stages[3].shows);  // its lines alone make it a stage of its own: never active on an Unknown `when`
  const nlohmann::json r = p.resolved(3);
  CHECK_FALSE(r["stage"].contains("seed"));
  CHECK(r.dump().find("Over here") == std::string::npos);
  CHECK(r.dump().find("Leave me be") == std::string::npos);
  // Without a persona [seed], a stage's lines still serve, and the stages before them have none.
  const std::string alone = std::string(kWren) + "[stages.seed]\ngreet = [\"Oh. You.\", \"Leave me be.\", \"Not now.\"]\n";
  const auto files2 = pack_of(kIndex, alone.c_str());
  auto pack2 = load_content(files2);
  REQUIRE(pack2.has_value());
  CHECK(pack2->personas.at(0).seed_at(0, "greet").empty());
  CHECK(pack2->personas.at(0).seed_at(1, "greet").size() == 3);
  // The base stage's seed is the persona's [seed]; a stage's lines are held as the persona's are: three, 20 words.
  const std::string base = with(kWren, "forbid = [\"where the boats went\"]\n",
                                "forbid = [\"where the boats went\"]\n[stages.seed]\ngreet = [\"A.\", \"B.\", \"C.\"]\n");
  CHECK(has(errors_of(kIndex, base.c_str()), "stages[0].seed: the base stage's seed is the persona's [seed]"));
  const std::string two = std::string(kWren) + "[stages.seed]\ngreet = [\"Oh. You.\", \"Not now.\"]\n";
  CHECK(has(errors_of(kIndex, two.c_str()), "stages[1].seed.greet"));
  const std::string other = std::string(kWren) + "[stages.seed]\nidle = [\"A.\", \"B.\", \"C.\"]\n";
  CHECK(has(errors_of(kIndex, other.c_str()), "stages[1].seed"));
}

TEST_CASE("a persona met under a false name: a stage's own name holds until a later one sets another") {
  const std::string text = with(kWren, "state = \"asleep\"", "state = \"asleep\"\nname = \"Aldis\"") +
                           "[[stages]]\nid = \"after\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n"
                           "[[stages]]\nid = \"last\"\nwhen = \"runes >= 4\"\nname = \"Wren\"\n";
  auto pack = load_content(pack_of(kIndex, text.c_str()));
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  CHECK(p.name_at(0) == p.display_name_fallback);
  CHECK(p.name_at(1) == "Aldis");
  CHECK(p.name_at(2) == "Aldis");  // kept
  CHECK(p.name_at(3) == "Wren");
  CHECK(p.names() == std::vector<std::string>{p.display_name_fallback, "Aldis"});
  CHECK(p.stages[1].shows);
  CHECK(p.resolved(1).dump().find("Aldis") == std::string::npos);  // the prompt's words name it, its record does not
  const std::string base = with(kWren, "forbid = [\"where the boats went\"]\n",
                                "forbid = [\"where the boats went\"]\nname = \"Aldis\"\n");
  CHECK(has(errors_of(kIndex, base.c_str()), "stages[0].name: the base stage's is display_name_fallback"));
}

TEST_CASE("a stage's own self (StageSelf): how the persona looks and speaks from there on, kept by the later stages") {
  const std::string text = with(kWren, "schema = 1\n", "schema = 1\nreply_words_max = 30\n") +
                           "[stages.self]\nwhat_they_are = \"A heap of wet nets.\"\ncadence = \"In scraps.\"\n"
                           "register = \"broken\"\nreply_words_max = 10\nopeners = []\ntics = []\n"
                           "deflections = [\"Gone.\", \"Can't.\", \"No.\"]\n"
                           "[[stages]]\nid = \"after\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n"
                           "[[stages]]\nid = \"last\"\nwhen = \"runes >= 4\"\n[stages.self]\ncadence = \"Slow and whole.\"\n";
  auto pack = load_content(pack_of(kIndex, text.c_str()));
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  using Lines = std::vector<std::string>;
  // The first stage has the persona's own, and the prompt's record what the file holds.
  CHECK(p.words_at(0) == 30);
  CHECK(p.reg_at(0) == p.reg);
  CHECK(p.openers_at(0) == p.openers);
  CHECK(p.tics_at(0) == p.tics);
  CHECK(p.deflections_at(0) == p.deflections);
  CHECK(p.resolved(0).value("reply_words_max", 0) == 30);
  // From the stage that sets them on, past one that sets nothing and one that sets another field.
  for (std::size_t i : {1, 2, 3, 9}) {
    CAPTURE(i);
    CHECK(p.words_at(i) == 10);
    CHECK(p.reg_at(i) == Register::Broken);
    CHECK(p.openers_at(i).empty());  // an empty list says "none"
    CHECK(p.tics_at(i).empty());
    CHECK(p.deflections_at(i) == Lines{"Gone.", "Can't.", "No."});
    const nlohmann::json r = p.resolved(i);
    CHECK(r["public"]["what_they_are"] == "A heap of wet nets.");
    CHECK(r["voice"]["cadence"] == (i < 3 ? "In scraps." : "Slow and whole."));
    CHECK(r["voice"]["openers"].empty());
    CHECK(r["register"] == "broken");
    CHECK(r["reply_words_max"] == 10);
    CHECK(r.dump().find("Can't.") == std::string::npos);  // the deflections are never in a prompt
  }
  CHECK(p.stages[1].shows);
  CHECK_FALSE(p.stages[2].shows);
  CHECK(p.stages[3].shows);  // never active on an Unknown `when`
  // The player's own length and register stand everywhere but where the stage sets them.
  Persona q = p;
  q.layer.emplace();
  q.layer->fields = {{"reply_words_max", 20}, {"register", "colloquial"}};
  CHECK(q.resolved(0)["reply_words_max"] == 20);
  CHECK(q.resolved(0)["register"] == "colloquial");
  CHECK(q.resolved(1)["reply_words_max"] == 10);
  CHECK(q.resolved(1)["register"] == "broken");
  // The base stage's is the persona's own; the table is never empty, and holds the caps of the persona's fields.
  const std::string base = with(kWren, "forbid = [\"where the boats went\"]\n",
                                "forbid = [\"where the boats went\"]\n[stages.self]\nrole = \"a heap\"\n");
  CHECK(has(errors_of(kIndex, base.c_str()), "stages[0].self: the base stage's is the persona's own"));
  CHECK(has(errors_of(kIndex, (std::string(kWren) + "[stages.self]\n").c_str()), "stages[1].self: must set one of its fields"));
  CHECK(has(errors_of(kIndex, (std::string(kWren) + "[stages.self]\nreply_words_max = 9\n").c_str()),
            "stages[1].self.reply_words_max"));
  CHECK(has(errors_of(kIndex, (std::string(kWren) + "[stages.self]\ndeflections = [\"No.\"]\n").c_str()),
            "stages[1].self.deflections"));
  CHECK(has(errors_of(kIndex, (std::string(kWren) + "[stages.self]\nseeks = [\"a\", \"b\", \"c\"]\n").c_str()),
            "stages[1].self.seeks"));
  CHECK(has(errors_of(kIndex, (std::string(kWren) + "[stages.self]\nties = [\"a net\"]\n").c_str()), "stages[1].self"));
}

TEST_CASE("a stage's own wants, sentence and lines (Lore's B102), and what a new register does to the standing ones") {
  const std::string text =
      with(kWren, "[voice]\n",
           "[private]\nseeks = [\"dry nets\"]\n[voice]\nstyle = \"Dry and quick.\"\nexamples = [\"Mind the mud.\"]\n") +
      "[stages.self]\nseeks = [\"the ford mended: next, two dry poles\"]\n"
      "[[stages]]\nid = \"hoarse\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n[stages.self]\nregister = \"broken\"\n"
      "[[stages]]\nid = \"whole\"\nwhen = \"runes >= 4\"\n[stages.self]\nregister = \"formal\"\nstyle = \"Slow and even.\"\n";
  auto pack = load_content(pack_of(kIndex, text.c_str()));
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  using Lines = std::vector<std::string>;
  const auto at = [&](std::size_t i) { return p.resolved(i); };
  CHECK(at(0)["private"]["seeks"] == Lines{"dry nets"});
  CHECK(at(0)["voice"]["style"] == "Dry and quick.");
  CHECK(at(1)["private"]["seeks"] == Lines{"the ford mended: next, two dry poles"});
  CHECK(at(1)["voice"]["style"] == "Dry and quick.");
  CHECK(at(1)["voice"]["examples"] == Lines{"Mind the mud."});
  // A register with no sentence of its own speaks as the register does; the wants stay the last stage's.
  CHECK_FALSE(at(2)["voice"].contains("style"));
  CHECK_FALSE(at(2)["voice"].contains("examples"));
  CHECK(at(2)["private"]["seeks"] == Lines{"the ford mended: next, two dry poles"});
  // One with its own sentence has it, and no example of the voice before.
  CHECK(at(3)["voice"]["style"] == "Slow and even.");
  CHECK_FALSE(at(3)["voice"].contains("examples"));
}

TEST_CASE("whom a persona serves and what it likes to talk of, by stage (K852.5)") {
  const std::string base = with(kWren, "[voice]\n", "[private]\nallegiance = \"the ford's folk\"\n[voice]\n");
  const std::string text =
      with(base.c_str(), "schema = 1\n", "schema = 1\nsubjects = [\"nets\", \"the ford\", \"rain\"]\n") +
      "[stages.self]\nallegiance = \"whoever mends the ford\"\n"
      "[[stages]]\nid = \"after\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n[stages.self]\n"
      "subjects = [\"the new poles\", \"dry feet\", \"the old ford\"]\n"
      "[[stages]]\nid = \"last\"\nwhen = \"runes >= 4\"\n";
  auto pack = load_content(pack_of(kIndex, text.c_str()));
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  using Lines = std::vector<std::string>;
  CHECK(p.resolved(0)["private"]["allegiance"] == "the ford's folk");
  CHECK(p.subjects_at(0) == Lines{"nets", "the ford", "rain"});
  CHECK(p.resolved(1)["private"]["allegiance"] == "whoever mends the ford");
  CHECK(p.subjects_at(1) == Lines{"nets", "the ford", "rain"});
  for (const std::size_t i : {2, 3}) {
    CHECK(p.resolved(i)["private"]["allegiance"] == "whoever mends the ford");
    CHECK(p.subjects_at(i) == Lines{"the new poles", "dry feet", "the old ford"});
    CHECK_FALSE(p.resolved(i).contains("subjects"));  // no prompt of a talk holds them
  }
  CHECK(p.stages[1].shows);  // never active on an Unknown `when`
  // The player's own list holds at every stage.
  Persona q = p;
  q.layer.emplace();
  q.layer->fields = {{"subjects", {"eels"}}};
  CHECK(q.subjects_at(0) == Lines{"eels"});
  CHECK(q.subjects_at(3) == Lines{"eels"});
  CHECK(has(errors_of(kIndex, (std::string(kWren) + "[stages.self]\nsubjects = [\"one\", \"two\"]\n").c_str()),
            "stages[1].self.subjects"));
}

TEST_CASE("a stage's register alone, for a character whose file has no voice of its own") {
  const std::string voice = "[voice]\nopeners = [\"So,\", \"Well,\"]\n"
                            "tics = [ { text = \"Mark my words.\", max_per_conversation = 2 } ]\n";
  const std::string text = with(kWren, voice, "") + "[stages.self]\nregister = \"broken\"\n";
  auto pack = load_content(pack_of(kIndex, text.c_str()));
  REQUIRE(pack.has_value());
  const nlohmann::json r = pack->personas.at(0).resolved(1);
  CHECK(r["register"] == "broken");
  CHECK_FALSE(r.contains("voice"));
}

TEST_CASE("the names a persona calls others by, and what one who doesn't know it sees, by stage") {
  const std::string seen = with(kWren, "schema = 1\n",
                                "schema = 1\nseen_as = \"a mender of nets\"\n"
                                "calls = [{ who = \"kale\", name = \"the peddler\" }]\n");
  const std::string text = with(seen.c_str(), "state = \"asleep\"", "state = \"asleep\"\nseen_as = \"a sleeper\"") +
                           "[[stages]]\nid = \"after\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n";
  const auto files = pack_of(kIndex, text.c_str());
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  REQUIRE(p.calls.size() == 1);
  CHECK(p.calls[0].who == "kale");
  CHECK(p.calls[0].name == "the peddler");
  CHECK(p.seen_as_at(0) == "a mender of nets");
  CHECK(p.seen_as_at(1) == "a sleeper");
  CHECK(p.seen_as_at(2) == "a sleeper");  // kept
  CHECK(p.stages[1].shows);
  // Neither is ever in a prompt's record.
  CHECK(p.resolved(1).dump().find("a sleeper") == std::string::npos);
  CHECK(p.resolved(1).dump().find("peddler") == std::string::npos);
  const auto bad = [&](const char* more) {
    return errors_of(kIndex, with(kWren, "schema = 1\n", (std::string("schema = 1\n") + more).c_str()).c_str());
  };
  CHECK(has(bad("calls = [{ who = \"wren\", name = \"Me\" }]\n"), "calls.who: is the persona itself"));
  CHECK(has(bad("calls = [{ who = \"kale\", name = \"A\" }, { who = \"kale\", name = \"B\" }]\n"),
            "is called by two names"));
  CHECK(has(bad("calls = [{ who = \"kale\" }]\n"), "calls[0].name"));
  CHECK(has(errors_of(kIndex, with(kWren, "at = \"limgrave\"", "at = \"limgrave\"\nseen_as = \"A.\"").c_str()),
            "stages[0].seen_as: the base stage's is the persona's own"));
}

TEST_CASE("a stage's summary: who a persona has become, for the decisions alone, kept by the later stages") {
  const std::string text = with(kWren, "state = \"asleep\"", "state = \"asleep\"\nsummary = \"A keeper of bees.\"") +
                           "[[stages]]\nid = \"after\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n"
                           "[public]\nsummary = \"A mender of nets.\"\n";
  CHECK(has(errors_of(kIndex, with(kWren, "at = \"limgrave\"", "at = \"limgrave\"\nsummary = \"A.\"").c_str()),
            "stages[0].summary: the base stage's is public.summary"));
  const auto files = pack_of(kIndex, text.c_str());
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  CHECK(p.summary_at(0) == "A mender of nets.");
  CHECK(p.summary_at(1) == "A keeper of bees.");
  CHECK(p.summary_at(2) == "A keeper of bees.");  // kept
  CHECK(p.summary_at(9) == "A keeper of bees.");  // past the last: the last
  CHECK(p.stages[1].shows);
  CHECK_FALSE(p.stages[2].shows);
  // Its own prompt keeps the first meeting's, and holds nothing of the stage's.
  const nlohmann::json r = p.resolved(1);
  CHECK(r["public"]["summary"] == "A mender of nets.");
  CHECK(r.dump().find("keeper of bees") == std::string::npos);
}

TEST_CASE("a stage's name: what the speaker is called from there on, kept by the later stages") {
  const std::string text = with(kWren, "state = \"asleep\"", "state = \"asleep\"\nname = \"Jenny\"") +
                           "[[stages]]\nid = \"after\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n";
  CHECK(has(errors_of(kIndex, with(kWren, "at = \"limgrave\"", "at = \"limgrave\"\nname = \"Jenny\"").c_str()),
            "stages[0].name: the base stage's is display_name_fallback"));
  CHECK(has(errors_of(kIndex, with(kWren, "state = \"asleep\"", "state = \"asleep\"\nname = \"\"").c_str()),
            "stages[1].name: is empty"));
  const auto files = pack_of(kIndex, text.c_str());
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  CHECK(p.name_at(0) == p.display_name_fallback);
  CHECK(p.name_at(1) == "Jenny");
  CHECK(p.name_at(2) == "Jenny");  // kept
  CHECK(p.name_at(9) == "Jenny");  // past the last: the last
  CHECK(p.stages[1].shows);        // another name shows who they are: never on an Unknown `when`
  CHECK_FALSE(p.stages[2].shows);
}

TEST_CASE("a stage's journey_on and journey_fell: when its step stands, and its line on the fell step (K72)") {
  const std::string pair = "state = \"asleep\"\njourney = \"A line.\"\njourney_title = \"A title\"";
  const auto load = [](const std::string& text) {
    const auto files = pack_of(kIndex, text.c_str());
    return load_content(files);
  };
  // Seen and event, on a later stage with its line; unset is the meeting.
  for (const auto& [word, on] : {std::pair{"seen", PersonaStage::JourneyOn::Seen},
                                 std::pair{"event", PersonaStage::JourneyOn::Event}}) {
    CAPTURE(word);
    const auto pack =
        load(with(kWren, "state = \"asleep\"", pair + "\njourney_on = \"" + std::string(word) + "\""));
    REQUIRE(pack.has_value());
    CHECK(pack->personas.at(0).stages[1].journey_on == on);
    CHECK(pack->personas.at(0).stages[0].journey_on == PersonaStage::JourneyOn::Meeting);
  }
  const std::string other = with(kWren, "state = \"asleep\"", pair + "\njourney_on = \"talk\"");
  CHECK_FALSE(load(other).has_value());
  // It needs the line it places, and never stands on the base stage, whose line is the first meeting's.
  const std::string bare = with(kWren, "state = \"asleep\"", "state = \"asleep\"\njourney_on = \"seen\"");
  CHECK(has(errors_of(kIndex, bare.c_str()), "stages[1].journey_on: needs journey, the line it places"));
  const std::string base = with(kWren, "road = ", "journey_on = \"seen\"\njourney = \"A line.\"\n"
                                                  "journey_title = \"A title\"\nroad = ");
  CHECK(has(errors_of(kIndex, base.c_str()), "stages[0].journey_on: never on the base stage"));
  // But a base stage that refuses talk has no first talk to stand at: it may stand at the first sighting alone.
  const auto shut = load(with(base, "journey_on = \"seen\"", "chat = \"refuse\"\njourney_on = \"seen\""));
  REQUIRE(shut.has_value());
  CHECK(shut->personas.at(0).stages[0].journey_on == PersonaStage::JourneyOn::Seen);
  const std::string change = with(base, "journey_on = \"seen\"", "chat = \"refuse\"\njourney_on = \"event\"");
  CHECK(has(errors_of(kIndex, change.c_str()), "stages[0].journey_on: never on the base stage"));
  // The fell line: alone, on any stage, at most 48 words; a stage of its own, and never in a prompt.
  const auto fell = load(with(with(kWren, "gist = \"You have met before.\"\n", ""), "state = \"asleep\"",
                              "state = \"asleep\"\njourney_fell = \"The netmender fell at the ford.\""));
  REQUIRE(fell.has_value());
  const Persona& p = fell->personas.at(0);
  CHECK(p.stages[1].journey_fell == "The netmender fell at the ford.");
  CHECK(p.stages[1].journey.empty());
  CHECK(p.stages[1].shows);
  CHECK(p.resolved(1).dump().find("netmender") == std::string::npos);
  std::string long_line;
  for (int i = 0; i < 49; ++i) long_line += i == 0 ? "word" : " word";
  const std::string longer =
      with(kWren, "state = \"asleep\"", "state = \"asleep\"\njourney_fell = \"" + long_line + "\"");
  CHECK(has(errors_of(kIndex, longer.c_str()), "stages[1].journey_fell: is longer than 48 words"));
}

TEST_CASE("O242: a presence with no body: its kind, its stages, each of which shows, and the regions it leaves out") {
  const std::string there = "[presence]\nby = \"tarnished\"\nstages = [\"later\"]\nnot_in = [\"roundtable\"]\n[voice]";
  const std::string text = with(kWren, "[voice]", there);
  const auto files = pack_of(kIndex, text.c_str());
  const auto pack = load_content(files);
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  REQUIRE(p.presence.has_value());
  CHECK(p.presence->by == Presence::By::Tarnished);
  CHECK(p.presence->stages == std::vector<std::string>{"later"});
  CHECK(p.presence->not_in == std::vector<std::string>{"roundtable"});
  CHECK_FALSE(p.presence->at(p, 0));
  CHECK(p.presence->at(p, 1));
  CHECK_FALSE(p.presence->at(p, 2));
  CHECK(p.stages[1].shows);  // it waits for its flags
  // Code's alone: nothing of it is in the record a prompt is rendered from.
  CHECK(p.resolved(1).dump().find("roundtable") == std::string::npos);
  CHECK_FALSE(load_content(pack_of(kIndex, kWren))->personas.at(0).presence.has_value());
  const std::string base = with(text, "stages = [\"later\"]", "stages = [\"base\"]");
  CHECK(has(errors_of(kIndex, base.c_str()), "presence.stages: never the base stage"));
  const std::string none = with(text, "stages = [\"later\"]", "stages = [\"after\"]");
  CHECK(has(errors_of(kIndex, none.c_str()), "presence.stages: names no stage of this file"));
  const std::string empty = with(text, "stages = [\"later\"]", "stages = []");
  CHECK(has(errors_of(kIndex, empty.c_str()), "presence.stages"));
  const std::string other = with(text, "by = \"tarnished\"", "by = \"air\"");
  CHECK(has(errors_of(kIndex, other.c_str()), "presence.by"));
  // The switch by where it is, unless the file names another; one that never begins, and one that takes nothing in.
  CHECK(p.presence->off_by == Presence::Switch::InDoll);
  CHECK(p.presence->witnesses);
  const std::string stone =
      with(text, "by = \"tarnished\"", "by = \"tarnished\"\nswitch = \"in_stone\"\nwitnesses = false\nwhere = \"You are in a stone.\"");
  const auto quiet = load_content(pack_of(kIndex, stone.c_str()));
  REQUIRE(quiet.has_value());
  CHECK(quiet->personas.at(0).presence->off_by == Presence::Switch::InStone);
  CHECK_FALSE(quiet->personas.at(0).presence->witnesses);
  CHECK(quiet->personas.at(0).presence->where == "You are in a stone.");
  CHECK(p.presence->where.empty());
  CHECK_FALSE(quiet->personas.at(0).shut_in(0));
  CHECK(quiet->personas.at(0).shut_in(1));
  CHECK_FALSE(p.shut_in(1));
  const std::string lamp = with(text, "by = \"tarnished\"", "by = \"tarnished\"\nswitch = \"in_lamp\"");
  CHECK(has(errors_of(kIndex, lamp.c_str()), "presence.switch"));
  // The two who ship with one (proposal 0016): by their files alone.
  const auto shipped = load_content(builtin_content());
  REQUIRE(shipped.has_value());
  std::map<std::string, Presence::By> who;
  for (const Persona& q : shipped->personas) {
    if (q.presence) who[q.id] = q.presence->by;
  }
  CHECK(who == std::map<std::string, Presence::By>{{"melina", Presence::By::Grace},
                                                       {"ranni", Presence::By::Tarnished},
                                                       {"latenna", Presence::By::Tarnished},
                                                       {"sellen", Presence::By::Tarnished}});
}

TEST_CASE("O245: the visits of one who travels along later: their stages, regions, words and moments") {
  const std::string visits =
      "[presence]\nby = \"tarnished\"\nstages = [\"later\"]\n"
      "[presence.visits]\nstages = [\"tower\"]\nnot_in = [\"roundtable\"]\nwhere = \"You show yourself to them.\"\n"
      "[[presence.visits.moment]]\non = \"land\"\nwords = \"They came into {}, a new land.\"\n"
      "[[presence.visits.moment]]\non = \"quiet\"\nwords = \"It has been quiet.\"\n[voice]";
  const std::string text = with(kWren, "[voice]", visits) + "[[stages]]\nid = \"tower\"\nwhen = \"runes >= 3\"\nstate = \"awake\"\n";
  const auto errors = [&](const char* from, const char* to) {
    return errors_of(kIndex, with(text, from, to).c_str());
  };
  const auto pack = load_content(pack_of(kIndex, text.c_str()));
  if (!pack) {
    for (const ContentError& e : pack.error()) MESSAGE(describe(e));
  }
  REQUIRE(pack.has_value());
  const Persona& p = pack->personas.at(0);
  REQUIRE(p.presence.has_value());
  REQUIRE(p.presence->visits.has_value());
  const Visits& v = *p.presence->visits;
  CHECK(v.at(p, 2));
  CHECK_FALSE(v.at(p, 0));
  CHECK_FALSE(v.at(p, 1));
  CHECK_FALSE(p.presence->at(p, 2));  // she is not with them for good at it
  CHECK(p.stages[2].shows);
  CHECK(v.not_in == std::vector<std::string>{"roundtable"});
  CHECK(v.where == "You show yourself to them.");
  REQUIRE(v.moments.size() == 2);
  CHECK(v.moments[0].on == VisitMoment::On::Land);
  CHECK(visit_words(v.moments[0], "the Fen") == "They came into the Fen, a new land.");
  CHECK(v.moments[1].on == VisitMoment::On::Quiet);
  CHECK(visit_words(v.moments[1], "the Fen") == "It has been quiet.");
  CHECK(p.resolved(2).dump().find("show yourself") == std::string::npos);  // no block reads the rule itself
  CHECK(has(errors("stages = [\"tower\"]", "stages = [\"base\"]"), "presence.visits.stages: never the base stage"));
  CHECK(has(errors("stages = [\"tower\"]", "stages = [\"after\"]"), "presence.visits.stages: names no stage of this file"));
  CHECK(has(errors("stages = [\"tower\"]", "stages = [\"later\"]"),
            "presence.visits.stages: one it is always there at needs no visit"));
  CHECK(has(errors("by = \"tarnished\"", "by = \"grace\""), "presence.visits: only one who later travels with the Tarnished"));
  CHECK(has(errors("on = \"quiet\"", "on = \"noon\""), "presence.visits.moment[1].on"));
  CHECK(has(errors("on = \"quiet\"", "on = \"world\""), "presence.visits.moment[1].is: a world stage for `world`"));
  CHECK(has(errors("on = \"quiet\"", "on = \"foe\"\nis = \"fen\""), "presence.visits.moment[1].is: a world stage for"));
  CHECK(has(errors("It has been quiet.", "It has been quiet in {}."),
            "presence.visits.moment[1].words: only a land has a name to stand for the braces"));
  // The one who ships with them (proposal 0016 §12).
  const auto shipped = load_content(builtin_content());
  REQUIRE(shipped.has_value());
  for (const Persona& q : shipped->personas) CHECK((q.presence && q.presence->visits) == (q.id == "ranni"));
}

TEST_CASE("the overrides replace a shipped file whole and add their own") {
  auto files = content_with_overrides();
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  REQUIRE(pack->rows.size() == 1);
  REQUIRE(pack->rows[0].npc_params.size() == 1);
  CHECK(pack->rows[0].npc_params[0].param == 81100);
  CHECK(pack->rows[0].test_only);  // the binding is the tests', and the persona stays a test persona
  // A file of the overrides' own, beside the shipped ones.
  files.push_back(ContentFile{"prompts/dialogue/00_frame.md", "invented", ContentOrigin::Override});
  auto with_other = load_content(files);
  REQUIRE(with_other.has_value());
  // The shipped prompts and lexicon are others too, and the override's file is added beside them.
  REQUIRE(with_other->others.size() == pack->others.size() + 1);
  const auto added = std::find_if(with_other->others.begin(), with_other->others.end(),
                                  [](const ContentFile& f) { return f.path == "prompts/dialogue/00_frame.md"; });
  REQUIRE(added != with_other->others.end());
  CHECK(added->origin == ContentOrigin::Override);
  CHECK(std::any_of(pack->others.begin(), pack->others.end(),
                    [](const ContentFile& f) { return f.path == "lexicon/banned.toml"; }));
  CHECK(with_other->hash == pack->hash);  // other files are A's, outside the hash
}

TEST_CASE("errors name the file, the line and the key, and never quote a value") {
  SUBCASE("no index") {
    const std::vector<ContentFile> none;
    auto pack = load_content(none);
    REQUIRE_FALSE(pack.has_value());
    CHECK(has(pack.error(), "identity/personas.toml:0: is missing"));
  }
  SUBCASE("an unknown key") {
    const std::string bad = with(kWren, "[voice]", "secret_lore = \"the hidden boats\"\n[voice]");
    const auto e = errors_of(kIndex, bad.c_str());
    CHECK(has(e, "personas/wren.toml:9: (top): has an unknown key \"secret_lore\""));
    CHECK_FALSE(has(e, "hidden boats"));
  }
  SUBCASE("over a cap in words") {
    const std::string bad = with(kWren, "id = \"base\"", "id = \"base\"\nmood = \"one two three four five six seven eight nine\"");
    const auto e = errors_of(kIndex, bad.c_str());
    CHECK(has(e, "stages[0].mood: is longer than 8 words"));
    CHECK_FALSE(has(e, "seven eight"));
  }
  SUBCASE("too many openers, and an opener of two words") {
    const std::string bad = with(kWren, "openers = [\"So,\", \"Well,\"]", "openers = [\"A\", \"B\", \"C\", \"D\", \"E\"]");
    CHECK(has(errors_of(kIndex, bad.c_str()), "voice.openers: must hold 0 to 4 entries"));
    const std::string two = with(kWren, "openers = [\"So,\", \"Well,\"]", "openers = [\"Now then\"]");
    CHECK(has(errors_of(kIndex, two.c_str()), "voice.openers[0]: must be one word"));
  }
  SUBCASE("sixteen stages at most (NPC §3.2; WHY§1230)") {
    std::string more = kWren;
    for (int i = 0; i < 14; ++i) more += "[[stages]]\nid = \"s" + std::to_string(i) + "\"\nwhen = \"runes >= 2\"\nstate = \"awake\"\n";
    const auto files = pack_of(kIndex, more.c_str());
    const auto sixteen = load_content(files);
    CHECK(sixteen.has_value());
    more += "[[stages]]\nid = \"s14\"\nwhen = \"runes >= 2\"\n";
    CHECK(has(errors_of(kIndex, more.c_str()), "stages: must hold 1 to 16 entries"));
  }
  SUBCASE("a value of the wrong type, and one outside its closed set") {
    const std::string bad = with(kWren, "pronouns = \"she\"", "pronouns = 3");
    CHECK(has(errors_of(kIndex, bad.c_str()), "pronouns: must be a string"));
    const std::string reg = with(kWren, "register = \"colloquial\"", "register = \"shouty\"");
    CHECK(has(errors_of(kIndex, reg.c_str()), "register: must be one of archaic-regal, formal, colloquial, broken, chant"));
  }
  SUBCASE("a shipped persona records its provenance (PL12)") {
    const std::string bad = with(kWren, "review = \"ci\"\n", "");
    CHECK(has(errors_of(kIndex, bad.c_str()), "drafted, review: a shipped persona must set both (PL12)"));
    const std::string drafted = with(kWren, "drafted = \"hand\"", "drafted = \"dreamt\"");
    CHECK(has(errors_of(kIndex, drafted.c_str()), "drafted: must be one of hand, assisted"));
  }
  SUBCASE("the base stage's rules") {
    const std::string bad = with(with(kWren, "when = \"true\"", "when = \"runes >= 1\""), "road = \"You mend nets by the ford.\"\n", "");
    const auto e = errors_of(kIndex, bad.c_str());
    CHECK(has(e, "stages[0].when: the base stage's must be \"true\""));
    CHECK(has(e, "stages[0].road: the base stage must set it"));
  }
  SUBCASE("a ci: beckon only on a test persona") {
    const std::string bad =
        with(kWren, "where = \"at the ford\"", "where = \"at the ford\"\nbeckon = \"a word\"\nbeckon_src = \"ci:x\"");
    CHECK(has(errors_of(kIndex, bad.c_str()), "stages[0].beckon_src: a ci: record only on a test_only persona"));
  }
  SUBCASE("the record's id against its row's, and a missing record") {
    const std::string bad = with(kWren, "id = \"wren\"", "id = \"other\"");
    CHECK(has(errors_of(kIndex, bad.c_str()), "id: must be the id its row in identity/personas.toml gives"));
    const std::vector<ContentFile> only_index = {ContentFile{"identity/personas.toml", kIndex, ContentOrigin::Shipped}};
    auto pack = load_content(only_index);
    REQUIRE_FALSE(pack.has_value());
    CHECK(has(pack.error(), "persona.file: \"personas/wren.toml\" is missing"));
  }
  SUBCASE("the index's own rules") {
    const std::string twice = std::string(kIndex) + "[[persona]]\nid = \"wren\"\nfile = \"personas/wren.toml\"\n";
    CHECK(has(errors_of(twice.c_str(), kWren), "persona.id: \"wren\" is not unique"));
    const std::string path = with(kIndex, "personas/wren.toml", "../wren.toml");
    CHECK(has(errors_of(path.c_str(), kWren), "persona.file: must be personas/<slug>.toml"));
    const std::string shared = std::string(kIndex) +
                               "[[persona]]\nid = \"tam\"\nfile = \"personas/tam.toml\"\nenabled = false\n"
                               "npc_params = [ { param = 4100, form = \"default\" } ]\n";
    CHECK(has(errors_of(shared.c_str(), kWren), "persona.npc_params: a param row is bound to two personas"));
  }
  SUBCASE("refused before it is parsed, and too large") {
    const std::string bad = with(kWren, "schema = 1", "schema = 1\n\x01");
    CHECK(has(errors_of(kIndex, bad.c_str()), "is refused before it is parsed"));
    std::string big = kWren;
    big += "# " + std::string(25 * 1024, 'x') + "\n";
    CHECK(has(errors_of(kIndex, big.c_str()), "personas/wren.toml:0: is larger than 24 KB"));
  }
  SUBCASE("a disabled row's record is not read") {
    const std::string off = with(kIndex, "npc_params", "enabled = false\nnpc_params");
    const std::vector<ContentFile> only_index = {ContentFile{"identity/personas.toml", off, ContentOrigin::Shipped}};
    auto pack = load_content(only_index);
    REQUIRE(pack.has_value());
    CHECK(pack->personas.empty());
  }
}

TEST_CASE("a persona's portrait: its stages and its band, code only, and what the loader refuses (O243)") {
  const auto with_table = [](const std::string& table) { return std::string(kWren) + "[portrait]\n" + table; };
  auto pack = load_content(pack_of(kIndex, with_table("stages = [\"base\"]\nhigh_m = 1.6\n").c_str()));
  REQUIRE(pack);
  const Persona* p = pack->persona("wren");
  REQUIRE(p != nullptr);
  REQUIRE(p->portrait);
  CHECK(p->portrait->stages == std::vector<std::string>{"base"});
  CHECK(p->portrait->low_m == doctest::Approx(0.9f));
  CHECK(p->portrait->high_m == doctest::Approx(1.6f));
  CHECK_FALSE(p->resolved(0).contains("portrait"));  // no prompt reads it
  auto none = load_content(pack_of(kIndex, kWren));
  REQUIRE(none);
  CHECK_FALSE(none->persona("wren")->portrait);

  CHECK(has(errors_of(kIndex, with_table("high_m = 1.6\n").c_str()), "portrait.stages"));
  CHECK(has(errors_of(kIndex, with_table("stages = []\n").c_str()), "portrait.stages"));
  CHECK(has(errors_of(kIndex, with_table("stages = [\"nowhere\"]\n").c_str()),
            "portrait.stages: \"nowhere\" is no stage of the persona's"));
  const char* band = "portrait: low_m and high_m are metres above the feet";
  CHECK(has(errors_of(kIndex, with_table("stages = [\"base\"]\nhigh_m = 1.3\n").c_str()), band));
  CHECK(has(errors_of(kIndex, with_table("stages = [\"base\"]\nlow_m = -0.1\n").c_str()), band));
  CHECK(has(errors_of(kIndex, with_table("stages = [\"base\"]\nhigh_m = 4.5\n").c_str()), band));
  CHECK(has(errors_of(kIndex, with_table("stages = [\"base\"]\nhigh_m = nan\n").c_str()), band));
  CHECK(has(errors_of(kIndex, with_table("stages = [\"base\"]\nface = 1\n").c_str()),
            "portrait: has an unknown key \"face\""));
}

TEST_CASE("a content file is read up to 64 KB, and the flag catalogue, one table for the whole game, up to 256 KB") {
  CHECK(content_file_cap("personas/wren.toml") == 64 * 1024);
  CHECK(content_file_cap("regions.toml") == 64 * 1024);
  CHECK(content_file_cap(kCataloguePath) == 256 * 1024);
}

TEST_CASE("a player's own folder is read up to 256 files and 8 MB in all; a file that has no room takes none") {
  using Room = FolderBudget::Room;
  FolderBudget many;
  for (std::size_t i = 0; i < 256; ++i) {
    REQUIRE(many.room(100) == Room::Yes);
    many.kept(100);
  }
  CHECK(many.room(0) == Room::Files);
  FolderBudget large;
  for (std::size_t i = 0; i < 127; ++i) large.kept(64 * 1024);
  CHECK(large.room(64 * 1024) == Room::Yes);
  CHECK(large.room(64 * 1024 + 1) == Room::Bytes);
  CHECK(large.room(256 * 1024) == Room::Bytes);
  large.kept(64 * 1024);
  CHECK(large.room(0) == Room::Yes);
  CHECK(large.room(1) == Room::Bytes);
  CHECK(large.room(std::size_t{0} - 1) == Room::Bytes);
}
