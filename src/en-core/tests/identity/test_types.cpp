// NPC types and allowances (npc_types.hpp; NPC §1.4; DESIGN §7.6; O38, O41): the shipped catalogue, its lints, the
// shipped defaults per kind and the precedence: profile slot > other named slot > type > live kind > base kind >
// shipped default; reactions per id; unknown locked; actions and gestures never on. The player's tables are invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/npc_types.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

AllowSlots card(std::string_view id, std::optional<NpcKind> live = std::nullopt) {
  AllowSlots s;
  s.type = "card:" + std::string(id);
  s.kind = NpcKind::Humanoid;
  s.live = live;
  return s;
}

AllowSlots persona(std::string_view id) {
  AllowSlots s;
  s.profile = "persona:" + std::string(id);
  s.type = s.profile;
  s.kind = NpcKind::Named;
  return s;
}

AllowSet set(std::initializer_list<std::pair<Allow, bool>> keys, std::map<Reaction, bool> reactions = {}) {
  AllowSet out;
  for (const auto& [k, v] : keys) out.keys[static_cast<std::size_t>(k)] = v;
  out.reactions = std::move(reactions);
  return out;
}

}  // namespace

TEST_CASE("types.toml: every shipped card has its type, labelled in our words; the kinds' rules and families") {
  const Identity id = loaded(builtin_content());
  const TypeTable& t = id.types();
  for (const Card& c : id.cards().cards) {
    CAPTURE(c.id);
    const NpcType* ty = t.card_type(c.id);
    REQUIRE(ty != nullptr);
    CHECK(ty->kind == NpcKind::Humanoid);
    CHECK(ty->id == "card:" + c.id);
    CHECK_FALSE(ty->label.empty());
  }
  CHECK(t.match(46000100, 4000, {})->id == "creature:troll");
  CHECK(t.match(32001110, 3200, {})->id == "merchant:nomadic");
  CHECK(t.match(21601033, 2160, {})->id == "folk:finger_reader");
  const std::array<std::string_view, 1> mount = {"mount"};
  CHECK(t.match(0, 8000, mount)->id == "mount");
  const std::array<std::string_view, 1> boss = {"boss"};
  CHECK(t.match(0, 0, boss)->kind == NpcKind::Boss);
  CHECK(t.match(0, 0, {}) == nullptr);  // unknown
  // No S3 result is recorded yet: every boss and named record reads unknown.
  CHECK(t.boss_scripted(10000000) == Scripted::Unknown);
  CHECK(t.named_scripted(523010000) == Scripted::Unknown);
}

TEST_CASE("allowances: the shipped defaults per kind (NPC §1.4's table)") {
  const Identity id = loaded(builtin_content());
  const TypeTable& t = id.types();
  const AllowTable none;
  CHECK(allowed(t, none, card("vulgar_militia"), Allow::Combat));
  CHECK(allowed(t, none, card("vulgar_militia"), Allow::GreetPlayer));  // never while hostile: a gate, not this
  CHECK_FALSE(allowed(t, none, card("vulgar_militia"), Allow::StageTalk));
  CHECK(allowed(t, none, persona("kale"), Allow::StageTalk));
  CHECK(allowed(t, none, persona("kale"), Allow::Reactions, Reaction::SawKill));
  // A card holding a boss bar takes the boss's defaults for what its type does not set: no greeting, combat on.
  CHECK_FALSE(allowed(t, none, card("vulgar_militia", NpcKind::Boss), Allow::GreetPlayer));
  CHECK(allowed(t, none, card("vulgar_militia", NpcKind::Boss), Allow::BossFight));
  AllowSlots troll;
  troll.type = "creature:troll";
  troll.kind = NpcKind::Creature;
  CHECK_FALSE(allowed(t, none, troll, Allow::Dialogue));
  CHECK(allowed(t, none, troll, Allow::Combat));
  CHECK_FALSE(allowed(t, none, troll, Allow::Reactions, Reaction::Idle));
  AllowSlots summon;
  summon.type = "summon:npc";
  summon.kind = NpcKind::Summon;
  CHECK(allowed(t, none, summon, Allow::Dialogue));
  CHECK_FALSE(allowed(t, none, summon, Allow::NpcToNpc));
  summon.type = "summon:spirit";
  CHECK_FALSE(allowed(t, none, summon, Allow::Dialogue));
}

TEST_CASE("allowances: the precedence, slot over named slot over type over live kind over kind") {
  const Identity id = loaded(builtin_content());
  const TypeTable& t = id.types();
  AllowTable player;
  player["kind:humanoid"] = set({{Allow::Combat, false}});
  CHECK_FALSE(allowed(t, player, card("vulgar_militia"), Allow::Combat));
  player["kind:boss"] = set({{Allow::Combat, true}});
  CHECK(allowed(t, player, card("vulgar_militia", NpcKind::Boss), Allow::Combat));  // the live kind over the kind
  player["card:vulgar_militia"] = set({{Allow::Combat, false}});
  CHECK_FALSE(allowed(t, player, card("vulgar_militia", NpcKind::Boss), Allow::Combat));  // the type over both
  CHECK(allowed(t, player, card("godrick_soldier", NpcKind::Boss), Allow::Combat));
  // A profile slot over all, and an other named slot below it.
  AllowSlots bound = card("godrick_soldier");
  bound.named = "named:523010000";
  bound.profile = "character:invented";
  player["named:523010000"] = set({{Allow::Autonomy, false}});
  CHECK_FALSE(allowed(t, player, bound, Allow::Autonomy));
  player["character:invented"] = set({{Allow::Autonomy, true}});
  CHECK(allowed(t, player, bound, Allow::Autonomy));
}

TEST_CASE("allowances: where an answer stands, for the page: the level's key, the shipped default, or nowhere") {
  const Identity id = loaded(builtin_content());
  const TypeTable& t = id.types();
  AllowTable player;
  CHECK(allow_answer(t, player, card("vulgar_militia"), Allow::Combat) == AllowAnswer{true, "humanoid", true});
  player["kind:humanoid"] = set({{Allow::Combat, false}});
  CHECK(allow_answer(t, player, card("vulgar_militia"), Allow::Combat) == AllowAnswer{false, "kind:humanoid", false});
  player["card:vulgar_militia"] = set({}, {{Reaction::LowHp, false}});
  CHECK(allow_answer(t, player, card("vulgar_militia"), Allow::Reactions, Reaction::LowHp) ==
        AllowAnswer{false, "card:vulgar_militia", false});
  CHECK(allow_answer(t, player, card("vulgar_militia"), Allow::Reactions, Reaction::Engaged).shipped);
  CHECK(allow_answer(t, player, card("vulgar_militia"), Allow::Actions) == AllowAnswer{});  // a later version's
  CHECK(allow_answer(t, player, AllowSlots{}, Allow::Dialogue) == AllowAnswer{});           // unknown: locked
}

TEST_CASE("allowances: reactions per id, then a level's reactions as a whole") {
  const Identity id = loaded(builtin_content());
  const TypeTable& t = id.types();
  AllowTable player;
  player["card:vulgar_militia"] = set({}, {{Reaction::GreetNpc, false}});  // its greetings only; answers stay
  CHECK_FALSE(allowed(t, player, card("vulgar_militia"), Allow::Reactions, Reaction::GreetNpc));
  CHECK(allowed(t, player, card("vulgar_militia"), Allow::Reactions, Reaction::Answer));
  player["kind:humanoid"] = set({{Allow::Reactions, false}});
  CHECK_FALSE(allowed(t, player, card("vulgar_militia"), Allow::Reactions, Reaction::Answer));
  player["card:vulgar_militia"] = set({}, {{Reaction::Answer, true}});
  CHECK(allowed(t, player, card("vulgar_militia"), Allow::Reactions, Reaction::Answer));
}

TEST_CASE("allowances only narrow: unknown is locked off, actions and gestures never on") {
  const Identity id = loaded(builtin_content());
  const TypeTable& t = id.types();
  AllowTable player;
  player["kind:humanoid"] = set({{Allow::Actions, true}, {Allow::Gestures, true}});
  CHECK_FALSE(allowed(t, player, card("vulgar_militia"), Allow::Actions));
  CHECK_FALSE(allowed(t, player, card("vulgar_militia"), Allow::Gestures));
  AllowSlots unknown;
  unknown.type = "unknown";
  unknown.kind = NpcKind::Unknown;
  player["kind:unknown"] = set({{Allow::Dialogue, true}});
  CHECK_FALSE(allowed(t, player, unknown, Allow::Dialogue));
  CHECK_FALSE(allowed(t, player, unknown, Allow::Combat));
  Behaviour b;
  b.allow = player;
  CHECK(check_behaviour(b) == std::optional<std::string>("allow.kind:humanoid.actions"));
}

TEST_CASE("types.toml: its lints, in fixed words") {
  const std::string shipped = shipped_text("identity/types.toml");
  const auto bad = [&](std::string_view from, std::string_view to) {
    return problems_of(shipped_with({over("identity/types.toml", with_replaced(shipped, from, to))}));
  };
  CHECK(has_problem(bad("id = \"creature:troll\"\nlabel = \"Troll\"\nkind = \"creature\"",
                        "id = \"creature:troll\"\nlabel = \"Troll\"\nkind = \"merchant\""),
                    "type[9].kind: is not the kind its id names"));
  CHECK(has_problem(bad("match = { card = \"demi_human\" }", "match = { range = [41000000, 41099999] }"),
                    "a card's type matches its card, and only a card's does"));
  CHECK(has_problem(bad("match = { range = [21600000, 21601099] }", "match = { card = \"demi_human\" }"),
                    "type[8].match: a card's type matches its card, and only a card's does"));
  CHECK(has_problem(bad("label = \"Troll\"", "label = \"A label of far more than thirty-two characters\""),
                    "must be a label of 1 to 32 characters"));
  CHECK(has_problem(bad("[default.mount]", "[default.\"creature:wyrm\"]\nlook = true\n[default.mount]"),
                    "default.creature:wyrm: has an unknown key \"look\""));
  CHECK(has_problem(bad("[default.mount]\ndialogue = false", "[default.mount]\ndialogue = \"no\""),
                    "default.mount.dialogue: must be true or false"));
  CHECK(has_problem(bad("actions = false", "actions = true"),  // the first table's, [default.named]
                    "default.named.actions: cannot be turned on in this version"));
  // A card with no type: the godrick soldier's type taken out.
  CHECK(has_problem(bad("id = \"card:godrick_soldier\"", "id = \"card:godrick_soldier_x\""),
                    "a card's type is card:<its card's id>"));
  // [[boss]] and [[named]] hold S3's scripted result by row or family, and nothing else. The shipped file's own
  // [[named]] (O250) is the first, above this place.
  const auto rec = bad("# ---- Others ----",
                       "[[boss]]\nmatch = { range = [10000000, 10009999] }\nscripted = \"none\"\n"
                       "[[named]]\nmatch = { param = 523010000 }\nscripted = \"none\"\nname = \"x\"\n");
  CHECK(has_problem(rec, "named[1]: has an unknown key \"name\""));
  auto fine = identity_of(
      shipped_with({over("identity/types.toml", with_replaced(shipped, "# ---- Others ----",
                                                              "[[boss]]\nmatch = { range = [10000000, 10009999] }\n"
                                                              "scripted = \"none\"\n"))}));
  REQUIRE(fine.has_value());
  CHECK(fine->types().boss_scripted(10000050) == Scripted::None);
  CHECK(fine->types().boss_scripted(10010000) == Scripted::Unknown);
}

TEST_CASE("types.toml: a record may hold a list of rows, each once; no row beside them is its") {
  const std::string shipped = shipped_text("identity/types.toml");
  const auto with = [&](std::string_view match) {
    return shipped_with({over("identity/types.toml",
                              with_replaced(shipped, "# ---- Others ----",
                                            "[[named]]\nmatch = " + std::string(match) + "\nscripted = \"none\"\n"))});
  };
  const auto id = identity_of(with("{ params = [10000050, 10000090] }"));
  REQUIRE(id.has_value());
  CHECK(id->types().named_scripted(10000050) == Scripted::None);
  CHECK(id->types().named_scripted(10000090) == Scripted::None);
  CHECK(id->types().named_scripted(10000060) == Scripted::Unknown);
  const auto refused = [&](std::string_view match, std::string_view what) {
    const auto got = identity_of(with(match));
    REQUIRE_FALSE(got.has_value());
    CHECK(has_problem(got.error(), what));
  };
  refused("{ params = [] }", "named[1].match.params: must hold a row");
  refused("{ params = [10000050, 10000050] }", "named[1].match.params: must be rows, each once");
  refused("{ params = [\"x\"] }", "named[1].match.params: must be rows, each once");
}

TEST_CASE("shipped types: a great foe is recorded as silent only where fights have shown it") {
  const auto id = identity_of(shipped_with({}));
  REQUIRE(id.has_value());
  CHECK(id->types().boss_scripted(48100020) == Scripted::None);
  CHECK(id->types().boss_scripted(48100920) == Scripted::None);
  CHECK(id->types().boss_scripted(48100000) == Scripted::Unknown);
  CHECK(id->types().boss_scripted(47500014) == Scripted::Unknown);  // one that speaks
}

TEST_CASE("types.toml: a row's own record goes before its card's word, either way") {
  const auto id = identity_of(shipped_with({over(
      "identity/types.toml", shipped_text("identity/types.toml") +
                                 "[[named]]\nmatch = { params = [10000050] }\nscripted = \"unknown\"\n"
                                 "[[named]]\nmatch = { params = [10000060] }\nscripted = \"none\"\n")}));
  REQUIRE(id.has_value());
  const TypeTable& t = id->types();
  CHECK(t.card_scripted(10000050, Scripted::None) == Scripted::Unknown);
  CHECK(t.card_scripted(10000060, Scripted::Unknown) == Scripted::None);
  CHECK(t.card_scripted(10000070, Scripted::None) == Scripted::None);
  CHECK(t.card_scripted(10000070, Scripted::Unknown) == Scripted::Unknown);
}

TEST_CASE("shipped cards: no common fighter has a line of the game's own, and a row with a voice is still held") {
  const auto id = identity_of(shipped_with({}));
  REQUIRE(id.has_value());
  for (const Card& c : id->cards().cards) CHECK_MESSAGE(c.scripted == Scripted::None, c.id);  // O250
  const TypeTable& t = id->types();
  CHECK(t.card_scripted(500000010, Scripted::None) == Scripted::Unknown);  // a voice of one land, with no name
  CHECK(t.card_scripted(524180068, Scripted::None) == Scripted::Unknown);  // somebody with a name, and none of ours
}

TEST_CASE("types.toml: whether a type's own live, or live in death; a type that doesn't say is unsaid") {
  const std::string shipped = shipped_text("identity/types.toml");
  const auto with = [&](std::string_view life) {
    return shipped_with({over("identity/types.toml",
                              with_replaced(shipped, "id = \"mount\"", "id = \"mount\"\n" + std::string(life)))});
  };
  const auto life_of = [&](std::string_view life) {
    const auto id = identity_of(with(life));
    REQUIRE(id.has_value());
    return id->types().type("mount")->life;
  };
  CHECK(life_of("") == Life::Unsaid);
  CHECK(life_of("life = \"living\"") == Life::Living);
  CHECK(life_of("life = \"in_death\"") == Life::InDeath);
  CHECK(has_problem(problems_of(with("life = \"dead\"")), ".life: must be one of living, in_death"));
  CHECK(has_problem(problems_of(with("life = true")), ".life: must be one of living, in_death"));
}

TEST_CASE("O193: the catalogue's [tags] words; a type's tags and a persona's among them") {
  const std::string shipped = shipped_text("identity/types.toml");
  const auto bad = [&](std::string_view from, std::string_view to) {
    return problems_of(shipped_with({over("identity/types.toml", with_replaced(shipped, from, to))}));
  };
  // A type's tag must be a word of [tags].
  CHECK(has_problem(bad("tags = { race = \"troll\" }", "tags = { race = \"giant\" }"),
                    "type \"creature:troll\".tags.race: is no word of [tags].race"));
  // The list's head alone, so that a word added to it later keeps the test.
  CHECK(has_problem(bad("race = [\"human\", \"demi_human\",", "race = [\"human\", \"Human\","),
                    "tags.race: must be a list of distinct words"));
  CHECK(has_problem(bad("[tags]\n", "[tags]\ncreed = [\"none\"]\n"), "tags: has an unknown key \"creed\""));
  // A persona's tags: words of the catalogue, or refused, naming the key.
  const std::string boc = shipped_text("personas/boc.toml");
  const auto boc_with = [&](std::string_view tags) {  // in place of his own tags (F1)
    return with_replaced(boc, "tags = { race = \"demi_human\" }", "tags = " + std::string(tags));
  };
  auto fine = identity_of(shipped_with({over("personas/boc.toml", boc_with("{ race = \"demi_human\" }"))}));
  REQUIRE_MESSAGE(fine.has_value(), (fine.has_value() ? std::string() : describe(fine.error().front())));
  CHECK(has_problem(problems_of(shipped_with({over("personas/boc.toml", boc_with("{ faction = \"tailors\" }"))})),
                    "tags.faction: is no word of identity/types.toml's [tags].faction (O193)"));
}

TEST_CASE("TagWords: the catalogue's [tags] read alone, the one reading TypeTable and the knowledge model share") {
  const std::string shipped = shipped_text("identity/types.toml");
  const auto file = [](std::string text) { return ContentFile{"identity/types.toml", std::move(text)}; };
  const auto words = TagWords::parse(file(shipped));
  REQUIRE_MESSAGE(words.has_value(), (words.has_value() ? std::string() : describe(words.error().front())));
  const Identity id = loaded(builtin_content());
  for (const std::string_view key : {"race", "faction"}) {
    CAPTURE(key);
    CHECK_FALSE(words->words(key).empty());
    CHECK(std::ranges::equal(words->words(key), id.types().tag_words().words(key)));
    for (const std::string& w : words->words(key)) CHECK(id.types().tag_word(key, w));
  }
  CHECK(words->has("race", "troll"));
  CHECK(words->has("faction", "roundtable"));
  CHECK_FALSE(words->has("race", "roundtable"));
  CHECK_FALSE(words->has("creed", "troll"));
  CHECK(words->words("creed").empty());
  // Only [tags]' own errors: a type in error elsewhere in the file is TypeTable's to report.
  CHECK(TagWords::parse(file(with_replaced(shipped, "tags = { race = \"troll\" }", "tags = { race = \"giant\" }")))
            .has_value());
  const auto unknown = TagWords::parse(file(with_replaced(shipped, "[tags]\n", "[tags]\ncreed = [\"none\"]\n")));
  REQUIRE_FALSE(unknown.has_value());
  CHECK(has_problem(unknown.error(), "tags: has an unknown key \"creed\""));
  const std::string_view races = "race = [\"human\", \"demi_human\",";  // the list's head alone, as above
  const auto twice = TagWords::parse(file(with_replaced(shipped, races, "race = [\"human\", \"human\",")));
  REQUIRE_FALSE(twice.has_value());
  CHECK(has_problem(twice.error(), "tags.race: must be a list of distinct words"));
  // A file with no [tags]: no words and no error; a file that is no TOML: its error.
  const auto none = TagWords::parse(file("schema = 1\n"));
  REQUIRE(none.has_value());
  CHECK(none->words("race").empty());
  CHECK_FALSE(TagWords::parse(file("[tags\n")).has_value());
}
