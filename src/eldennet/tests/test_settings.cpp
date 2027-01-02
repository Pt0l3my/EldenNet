// settings.toml for the first in-game build (settings.hpp): what v0.1 reads, what it accepts for later, what refuses
// the file (the defaults then), and the probe table only in a probe build. The files are invented.
#include <doctest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "en/llm/config.hpp"
#include "en/overlay/space.hpp"
#include "en/shell/settings.hpp"

using namespace en::shell;

TEST_CASE("settings: an empty file and a missing one give the defaults") {
  const LoadedSettings s = parse_settings("", false);
  CHECK_FALSE(s.refused);
  CHECK(s.settings.enabled);
  CHECK_FALSE(s.settings.record_sessions);
  CHECK(s.settings.log_level == LogLevel::Info);
  CHECK(s.settings.copy == CopyMode::Seh);
  CHECK(s.settings.overlay_connect);  // GraceUI's connect is on by default (part 12)
  CHECK_FALSE(s.settings.debug_panel);  // the F11 view is a developer view, off by default (PAGES SP8)
  CHECK(s.settings.probe.round == ProbeRound::None);
}

TEST_CASE("settings: what v0.1 reads") {
  const LoadedSettings s = parse_settings(R"(schema = 2
enabled = false
debug = { panel = true, record_sessions = true, record_redact_text = false, log_level = "debug" }
gal = { copy = "rpm" }
overlay = { connect = false }
)", false);
  REQUIRE_FALSE(s.refused);
  CHECK_FALSE(s.settings.enabled);
  CHECK(s.settings.debug_panel);
  CHECK_FALSE(s.settings.overlay_connect);
  CHECK(s.settings.record_sessions);
  CHECK(s.settings.log_level == LogLevel::Debug);
  CHECK(s.settings.copy == CopyMode::Rpm);
}

TEST_CASE("settings: the game's own talk is left alone unless the file says how much is done of it (O267)") {
  using en::core::TakenWay;
  const auto way = [](const char* word) {
    const LoadedSettings s = parse_settings("schema = 2\ndebug = { game_talk = \"" + std::string(word) + "\" }\n", false);
    REQUIRE_FALSE(s.refused);
    return s.settings.behaviour.game_talk;
  };
  CHECK(parse_settings("schema = 2\n", false).settings.behaviour.game_talk == TakenWay::Off);
  CHECK(way("off") == TakenWay::Off);
  CHECK(way("dry") == TakenWay::Dry);
  CHECK(way("after") == TakenWay::After);
  CHECK(way("over") == TakenWay::Over);
  CHECK(parse_settings("schema = 2\ndebug = { game_talk = \"on\" }\n", false).refused);
  // A test build's own way stands until the player's file says otherwise.
  const auto unsaid = [](const char* text) { return parse_settings(text, true, TakenWay::Dry).settings.behaviour.game_talk; };
  CHECK(unsaid("schema = 2\n") == TakenWay::Dry);
  CHECK(unsaid("schema = 2\nnobody = 1\n") == TakenWay::Dry);  // refused, so the defaults stand
  CHECK(unsaid("schema = 2\ndebug = { game_talk = \"off\" }\n") == TakenWay::Off);
  // Whatever the way, nothing is done without the player's yes, which is off until they give it.
  const auto done = [](const char* text) { return parse_settings(text, true, TakenWay::Dry).settings.behaviour.talk_way(); };
  CHECK(done("schema = 2\n") == TakenWay::Off);
  CHECK(done("schema = 2\nfeatures = { game_talks = true }\n") == TakenWay::Dry);
  CHECK(done("schema = 2\nfeatures = { game_talks = true }\ndebug = { game_talk = \"off\" }\n") == TakenWay::Off);
  CHECK(en::shell::game_talk_of("dry") == TakenWay::Dry);
  CHECK(en::shell::game_talk_of("over") == TakenWay::Over);
  CHECK(en::shell::game_talk_of("") == TakenWay::Off);
}

TEST_CASE("settings: ARCH §11.5's tables for later increments are accepted and not read") {
  const LoadedSettings s = parse_settings(R"(schema = 2
hotkeys = { talk = "T" }
ui = { hdr = "auto" }
budget = { requests_per_hour = 600 }
augur = { allow_custom_rules = false }
)", false);
  CHECK_FALSE(s.refused);
  CHECK(s.problems.empty());
  CHECK(s.settings.behaviour == en::core::Behaviour{});
}

TEST_CASE("settings: v0.4's pacing, reactions, autonomy, pools and allow are read for the core, within its bounds") {
  using en::core::Allow;
  using en::core::Reaction;
  // ARCH §11.5's own example, and some values of the player's.
  const LoadedSettings s = parse_settings(R"(schema = 2
autonomy = { enabled = false, period_s = 300, with_you_s = 1200 }
pacing   = { gap_s = 4, group_gap_s = 12.5, window_s = 90, fight_max = 4, idle_max = 0, talk_max = 2 }
pools = { max_jobs_per_session = 0 }
knowledge = { lines = 6 }
memory = { lines = 12 }
replies = { words_max = 45 }
safety = { level = "gentle" }
[reactions]
engaged      = { on = true, cooldown_s = 25 }
player_fell  = { on = false, cooldown_s = 0 }
news         = { on = true, cooldown_s = 120 }
[allow."kind:creature"]
dialogue = false
[allow."card:vulgar_militia"]
reactions = { greet_npc = false }
[allow."persona:patches"]
autonomy = false
reactions = { saw_kill = false }
[allow."named:523010000"]
reactions = false
)",
                                          false);
  REQUIRE_FALSE(s.refused);
  const en::core::Behaviour& b = s.settings.behaviour;
  CHECK_FALSE(b.autonomy.enabled);
  CHECK(b.autonomy.period_s == 300);
  CHECK(b.autonomy.with_you_s == 1200);
  CHECK(b.pacing.gap_s == 4.0f);
  CHECK(b.pacing.group_gap_s == 12.5f);
  CHECK(b.pacing.fight_max == 4);
  CHECK(b.pacing.idle_max == 0);
  CHECK(b.pacing.talk_max == 2);
  CHECK(b.pools.max_jobs_per_session == 0);
  CHECK(b.knowledge.lines == 6);
  CHECK(b.memory.lines == 12);
  CHECK(b.replies.words_max == 45);
  CHECK(b.safety == en::core::Safety::Gentle);
  CHECK(b.reactions.at(Reaction::Engaged).cooldown_s == 25);
  CHECK_FALSE(b.reactions.at(Reaction::PlayerFell).on);
  CHECK(b.reactions.at(Reaction::News).cooldown_s == 120);
  CHECK(b.reactions.at(Reaction::Idle).cooldown_s == 90);  // the rest keep the catalogue's
  REQUIRE(b.allow.size() == 4);
  CHECK(b.allow.at("kind:creature").keys[static_cast<std::size_t>(Allow::Dialogue)] == false);
  CHECK(b.allow.at("card:vulgar_militia").reactions.at(Reaction::GreetNpc) == false);
  CHECK(b.allow.at("persona:patches").keys[static_cast<std::size_t>(Allow::Autonomy)] == false);
  CHECK(b.allow.at("persona:patches").reactions.at(Reaction::SawKill) == false);
  CHECK(b.allow.at("named:523010000").keys[static_cast<std::size_t>(Allow::Reactions)] == false);
  CHECK_FALSE(en::core::check_behaviour(b).has_value());
  // Each out of bounds, of the wrong kind or no key of the file refuses the whole file, by its place.
  const std::vector<std::pair<const char*, const char*>> bad = {
      {"pacing = { gap_s = 0.2 }\n", "pacing.gap_s"},
      {"pacing = { idle_max = 9 }\n", "pacing.idle_max"},
      {"pacing = { ambient = 2 }\n", "pacing.ambient"},
      {"autonomy = { period_s = 10 }\n", "autonomy.period_s"},
      {"autonomy = { with_you_s = 30 }\n", "autonomy.with_you_s"},
      {"pools = { max_jobs_per_session = -1 }\n", "pools.max_jobs_per_session"},
      {"knowledge = { lines = 17 }\n", "knowledge.lines"},
      {"knowledge = { lines = 3 }\n", "knowledge.lines"},
      {"knowledge = { topics = 3 }\n", "knowledge.topics"},
      {"memory = { lines = 2 }\n", "memory.lines"},
      {"memory = { lines = 17 }\n", "memory.lines"},
      {"memory = { most = 3 }\n", "memory.most"},
      {"replies = { words_max = 9 }\n", "replies.words_max"},
      {"replies = { words_max = 81 }\n", "replies.words_max"},
      {"replies = { words = 40 }\n", "replies.words"},
      {"safety = { level = \"none\" }\n", "safety.level"},
      {"safety = { gore = true }\n", "safety.gore"},
      {"[reactions]\nautonomy = { on = false }\n", "reactions.autonomy"},
      {"[reactions]\nidle = { cooldown_s = 99999 }\n", "reactions.idle.cooldown_s"},
      {"[reactions]\nidle = { on = 1 }\n", "reactions.idle.on"},
      {"[reactions]\nidle = { often = 3 }\n", "reactions.idle.often"},
      {"[allow.\"kind:unknown\"]\ndialogue = true\n", "allow"},
      {"[allow.\"Kale\"]\ndialogue = true\n", "allow"},
      {"[allow.\"kind:humanoid\"]\nactions = true\n", "allow.\"kind:humanoid\".actions"},
      {"[allow.\"kind:humanoid\"]\nwalk = true\n", "allow.\"kind:humanoid\".walk"},
      {"[allow.\"kind:humanoid\"]\nreactions = { autonomy = false }\n", "allow.\"kind:humanoid\".reactions.autonomy"},
      {"[allow.\"kind:humanoid\"]\ncombat = \"off\"\n", "allow.\"kind:humanoid\".combat"},
  };
  for (const auto& [text, where] : bad) {
    CAPTURE(text);
    const LoadedSettings r = parse_settings(text, false);
    CHECK(r.refused);
    REQUIRE(r.problems.size() == 1);
    CHECK(r.problems[0].where == where);
    CHECK(r.settings.behaviour == en::core::Behaviour{});  // the defaults
  }
  // A key of the right form that names nothing loaded is kept: the core's to see, and it changes nothing.
  CHECK_FALSE(parse_settings("[allow.\"card:no_such_card\"]\ncombat = false\n", false).refused);
  // The pages' edits keep these tables as they are.
  const auto edited = edit_settings("schema = 2\npacing = { gap_s = 4 }\n[allow.\"kind:creature\"]\ndialogue = false\n",
                                    {SettingsEdit{"features.chat", false, false, {}}}, false);
  REQUIRE(edited.ok);
  const LoadedSettings back = parse_settings(edited.text, false);
  REQUIRE_FALSE(back.refused);
  CHECK(back.settings.behaviour.pacing.gap_s == 4.0f);
  CHECK(back.settings.behaviour.allow.contains("kind:creature"));
  CHECK_FALSE(back.settings.behaviour.features.chat);
}

TEST_CASE("settings: a page's change leaves the player's own notes and layout in the file") {
  const std::string text =
      "# what I changed, and why\nschema = 2\n\n[chat]\nrows = 9  # more to read\n\n[features]\ncallout = false\n# end\n";
  const auto rows = edit_settings(text, {SettingsEdit{"chat.rows", false, false, {}, true, 4.0}}, false);
  REQUIRE(rows.ok);
  std::string want = text;
  want.replace(want.find("rows = 9"), 8, "rows = 4");
  CHECK(rows.text == want);
  // A key the file has not got, in a table it has and in one it has not.
  const auto more = edit_settings(text, {SettingsEdit{"features.barks", false, false, {}},
                                         SettingsEdit{"journey.pictures", false, false, {}, true, 120.0}}, false);
  REQUIRE(more.ok);
  CHECK(more.text == "# what I changed, and why\nschema = 2\n\n[chat]\nrows = 9  # more to read\n\n[features]\n"
                     "callout = false\nbarks = false\n# end\n\n[journey]\npictures = 120\n");
}

TEST_CASE("settings: features and range are read for the core, within its bounds; the defaults otherwise (WHY§476)") {
  using en::core::Behaviour;
  CHECK(parse_settings("", false).settings.behaviour == Behaviour{});
  CHECK_FALSE(Behaviour{}.features.game_answers);  // it presses the game's keys for the player (O286)
  CHECK_FALSE(Behaviour{}.features.buy_here);      // and these buy something (O286's note of 2027-01-01)
  CHECK_FALSE(Behaviour{}.features.turns);         // it changes a place in the game (O261)
  LoadedSettings s = parse_settings(R"(schema = 2
features = { chat = false, barks = true, speak_up = false, callout = true, memory = true, labels = false, npc_to_npc = true, self_awareness = false, status_awareness = true, light_check = false, at_graces = false, in_doll = false, in_ashes = false, in_stone = false, fight_lines = false, game_talks = true, offers = false, game_answers = true, buy_here = true, turns = true }
range = { talk_m = 3, hear_m = 30.0, fight_m = 12.5 }
)",
                                    false);
  REQUIRE_FALSE(s.refused);
  const Behaviour& b = s.settings.behaviour;
  CHECK_FALSE(b.features.chat);
  CHECK_FALSE(b.features.speak_up);
  CHECK_FALSE(b.features.labels);
  CHECK_FALSE(b.features.self_awareness);
  CHECK(b.features.barks);
  CHECK(b.features.status_awareness);
  CHECK_FALSE(b.features.light_check);
  CHECK_FALSE(b.features.at_graces);
  CHECK_FALSE(b.features.in_doll);
  CHECK_FALSE(b.features.in_ashes);
  CHECK_FALSE(b.features.in_stone);
  CHECK_FALSE(b.features.fight_lines);
  CHECK(b.features.game_talks);
  CHECK_FALSE(b.features.offers);
  CHECK(b.features.game_answers);
  CHECK(b.features.buy_here);
  CHECK(b.features.turns);
  CHECK(b.range.talk_m == 3.0f);  // a whole number is a number too; the bounds are included
  CHECK(b.range.hear_m == 30.0f);
  CHECK(b.range.fight_m == 12.5f);
  CHECK_FALSE(en::core::check_behaviour(b).has_value());
  // ARCH §11.5's own file, as its defaults.
  s = parse_settings("features = { chat = true, barks = true, speak_up = true, callout = true, memory = true, labels = "
                     "true, npc_to_npc = true, self_awareness = true, status_awareness = true }\n"
                     "range    = { talk_m = 25.0, hear_m = 20.0, fight_m = 40.0 }\n",
                     false);
  REQUIRE_FALSE(s.refused);
  CHECK(s.settings.behaviour == Behaviour{});
  // Out of bounds, the wrong type, an unknown key or `features.ambient` (gone, ARCH §11.5): the whole file refused, the
  // defaults used, the problem's place named and never its value.
  for (const char* text : {"range = { talk_m = 2.5 }\n", "range = { hear_m = 31 }\n", "range = { fight_m = 9.99 }\n",
                           "range = { talk_m = nan }\n", "range = { talk_m = inf }\n", "range = { talk_m = \"8\" }\n",
                           "features = { chat = 1 }\n", "features = { ambient = \"off\" }\n",
                           "range = { reach_m = 8.0 }\n", "features = true\n",
                           "features = { chat = false }\nrange = { talk_m = 99 }\n"}) {
    INFO(text);
    const LoadedSettings r = parse_settings(text, false);
    CHECK(r.refused);
    REQUIRE(r.problems.size() == 1);
    CHECK(r.settings.behaviour == Behaviour{});
    CHECK(r.problems[0].problem.find("99") == std::string::npos);
    CHECK(r.problems[0].problem.find("2.5") == std::string::npos);
  }
  CHECK(parse_settings("range = { talk_m = 2.5 }\n", false).problems[0].where == "range.talk_m");
  CHECK(parse_settings("range = { talk_m = 2.5 }\n", false).problems[0].problem == "must be a number from 3 to 30");
}

TEST_CASE("settings: a pages' change of a behaviour key, on the behaviour held; bounds are the core's") {
  using en::core::Behaviour;
  CHECK(is_behaviour_key("features.chat"));
  CHECK(is_behaviour_key("features.status_awareness"));
  CHECK(is_behaviour_key("features.light_check"));
  CHECK(is_behaviour_key("features.at_graces"));
  CHECK(is_behaviour_key("features.in_doll"));
  CHECK(is_behaviour_key("features.in_ashes"));
  CHECK(is_behaviour_key("features.in_stone"));
  CHECK(is_behaviour_key("range.fight_m"));
  for (const char* k : {"features", "features.", "features.ambient", "range.reach_m", "debug.panel", "chat", ""}) {
    CHECK_FALSE(is_behaviour_key(k));
  }
  Behaviour b;
  SettingsEdit chat{"features.chat", false, false, {}};
  CHECK(edit_behaviour(b, chat));
  CHECK_FALSE(b.features.chat);
  SettingsEdit talk{"range.talk_m", false, false, {}, true, 12.0};
  CHECK(edit_behaviour(b, talk));
  CHECK(b.range.talk_m == 12.0f);
  CHECK_FALSE(b.features.chat);  // the earlier change held
  // The wrong type, or no behaviour key: false, and nothing changed.
  const Behaviour before = b;
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"features.chat", true, false, "off"}));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"features.chat", false, true, {}, true, 1.0}));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"range.talk_m", false, true, {}}));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"debug.panel", false, true, {}}));
  CHECK(b == before);
  // Out of bounds is taken here and refused by the core's check, by its key.
  CHECK(edit_behaviour(b, SettingsEdit{"range.hear_m", false, false, {}, true, 50.0}));
  CHECK(en::core::check_behaviour(b) == std::optional<std::string>("range.hear_m"));
  // A number written to settings.toml reads back.
  const auto written = edit_settings("schema = 2\n", {talk}, false);
  REQUIRE(written.ok);
  CHECK(parse_settings(written.text, false).settings.behaviour.range.talk_m == 12.0f);
  CHECK(edit_settings("schema = 2\n", {SettingsEdit{"range.talk_m", false, false, {}, true, 99.0}}, false).why ==
        "result_refused");
}

TEST_CASE("settings: Behaviour > Pacing's keys from a page: gaps, whole counts, bounds, the file, the values") {
  using en::core::Behaviour;
  const auto number = [](const char* key, double n) { return SettingsEdit{key, false, false, {}, true, n}; };
  for (const char* k : {"pacing.gap_s", "pacing.group_gap_s", "pacing.fight_max", "pacing.idle_max",
                        "pacing.talk_max"}) {
    CHECK(is_behaviour_key(k));
  }
  for (const char* k : {"pacing", "pacing.", "pacing.gap", "pacing.preset", "pacing.window_s"}) {
    CHECK_FALSE(is_behaviour_key(k));
  }
  // The window, a setting until 2026-12-23, is let be in a file that still has it; a wait above its most is that.
  const auto once = parse_settings("schema = 2\npacing = { window_s = 90 }\n"
                                   "reactions = { idle = { cooldown_s = 21600 }, news = { cooldown_s = 1801 }, "
                                   "status_foe = { cooldown_s = 301 }, low_hp = { cooldown_s = 300 } }\n", false);
  CHECK(once.problems.empty());
  CHECK(once.settings.behaviour.pacing == en::core::Pacing{});
  CHECK(once.settings.behaviour.reactions.at(en::core::Reaction::Idle).cooldown_s == 1800);
  CHECK(once.settings.behaviour.reactions.at(en::core::Reaction::News).cooldown_s == 1800);
  CHECK(once.settings.behaviour.reactions.at(en::core::Reaction::StatusFoe).cooldown_s == 300);  // a fight's, a status's
  CHECK(once.settings.behaviour.reactions.at(en::core::Reaction::LowHp).cooldown_s == 300);
  CHECK_FALSE(parse_settings("schema = 2\nreactions = { idle = { cooldown_s = 21601 } }\n", false).problems.empty());
  Behaviour b;
  // A change, on the behaviour held.
  CHECK(edit_behaviour(b, number("pacing.gap_s", 4.0)));
  CHECK(b.pacing.gap_s == 4.0f);
  CHECK(edit_behaviour(b, number("pacing.idle_max", 0.0)));
  CHECK(b.pacing.idle_max == 0);
  CHECK_FALSE(en::core::check_behaviour(b));
  const Behaviour before = b;
  CHECK_FALSE(edit_behaviour(b, number("pacing.fight_max", 2.5)));  // a count is whole
  CHECK_FALSE(edit_behaviour(b, number("pacing.fight_max", -1.0)));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"pacing.gap_s", true, false, "4"}));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"pacing.fight_max", false, true, {}}));
  CHECK_FALSE(edit_behaviour(b, number("pacing.preset", 1.0)));
  CHECK(b == before);
  // Out of bounds: refused by the core's check, by its key.
  CHECK(edit_behaviour(b, number("pacing.fight_max", 21.0)));
  CHECK(en::core::check_behaviour(b) == std::optional<std::string>("pacing.fight_max"));
  // A preset's edits written together, and read back.
  const auto written = edit_settings("schema = 2\n", {number("pacing.gap_s", 2.5), number("pacing.group_gap_s", 6.0),
                                                      number("pacing.fight_max", 8.0)}, false);
  REQUIRE(written.ok);
  const auto read = parse_settings(written.text, false);
  CHECK(read.problems.empty());
  CHECK(read.settings.behaviour.pacing.gap_s == 2.5f);
  CHECK(read.settings.behaviour.pacing.group_gap_s == 6.0f);
  CHECK(read.settings.behaviour.pacing.fight_max == 8);
}

TEST_CASE("settings: Speaking up's and Reactions' keys from a page, two tables deep, and written to the file") {
  using en::core::Behaviour;
  using en::core::Reaction;
  const auto number = [](const char* key, double n) { return SettingsEdit{key, false, false, {}, true, n}; };
  const auto flag = [](const char* key, bool on) { return SettingsEdit{key, false, on, {}}; };
  for (const char* k : {"autonomy", "autonomy.on", "reactions", "reactions.engaged", "reactions.engaged.",
                        "reactions..on", "reactions.on", "reactions.autonomy.on", "reactions.engaged.off",
                        "reactions.engaged.x.on", "allow.dialogue"}) {
    CHECK_FALSE(is_behaviour_key(k));
  }
  Behaviour b;
  CHECK(edit_behaviour(b, flag("reactions.greet_npc.on", false)));
  CHECK_FALSE(b.reactions.at(Reaction::GreetNpc).on);
  CHECK(b.reactions.at(Reaction::GreetPlayer).on);
  CHECK(edit_behaviour(b, number("reactions.low_hp.cooldown_s", 90.0)));
  CHECK(b.reactions.at(Reaction::LowHp).cooldown_s == 90);
  CHECK(edit_behaviour(b, flag("autonomy.enabled", false)));
  CHECK(edit_behaviour(b, number("autonomy.period_s", 300.0)));
  CHECK(edit_behaviour(b, number("autonomy.with_you_s", 900.0)));
  CHECK(b.autonomy.with_you_s == 900);
  CHECK_FALSE(b.autonomy.enabled);
  CHECK(b.autonomy.period_s == 300);
  const Behaviour before = b;
  CHECK_FALSE(edit_behaviour(b, number("reactions.idle.on", 0.0)));
  CHECK_FALSE(edit_behaviour(b, flag("reactions.idle.cooldown_s", true)));
  CHECK_FALSE(edit_behaviour(b, number("reactions.idle.cooldown_s", 1.5)));
  CHECK_FALSE(edit_behaviour(b, number("autonomy.enabled", 1.0)));
  CHECK(b == before);
  // The file: tables made as needed, what it held kept, and the whole read back.
  const std::vector<SettingsEdit> edits = {
      flag("reactions.greet_npc.on", false), number("reactions.low_hp.cooldown_s", 90.0),
      flag("autonomy.enabled", false), number("autonomy.period_s", 300.0), number("autonomy.with_you_s", 900.0)};
  const auto written = edit_settings("schema = 2\nreactions = { low_hp = { on = false } }\n", edits, false);
  REQUIRE(written.ok);
  const auto read = parse_settings(written.text, false);
  CHECK(read.problems.empty());
  Behaviour want = before;
  want.reactions.at(Reaction::LowHp).on = false;
  CHECK(read.settings.behaviour == want);
  CHECK(edit_settings("", {number("reactions.low_hp.cooldown_s", 21601.0)}, false).why == "result_refused");
  CHECK(edit_settings("", {flag("reactions.nobody.on", false)}, false).why == "result_refused");
  for (const char* k : {"on", "reactions.", ".on", "reactions..on", "reactions.low_hp.on.x"}) {
    CAPTURE(k);
    CHECK(edit_settings("", {flag(k, false)}, false).why == "unknown_key");
  }
  CHECK(edit_settings("schema = 2\n", {flag("schema.on", false)}, false).why == "not_a_table");
}

TEST_CASE("settings: every behaviour value the pages may show is the change that gives it") {
  using en::core::Behaviour;
  Behaviour b;
  b.pacing.gap_s = 1.1f;
  b.reactions.at(en::core::Reaction::News) = {false, 120};
  b.features.barks = false;
  b.autonomy = {false, 600};
  b.knowledge.lines = 6;
  b.memory.lines = 5;
  b.replies.words_max = 45;
  b.safety = en::core::Safety::Gentle;
  Behaviour from_defaults;
  std::map<std::string, double> numbers;
  for (const SettingsEdit& v : en::shell::behaviour_values(b)) {
    CAPTURE(v.key);
    CHECK(is_behaviour_key(v.key));
    CHECK(edit_behaviour(from_defaults, v));
    if (v.is_number) CHECK(numbers.emplace(v.key, v.number).second);
  }
  CHECK(from_defaults == b);
  CHECK(numbers.at("pacing.gap_s") == 1.1);  // as written, not the float's nearest
  CHECK_FALSE(edit_behaviour(from_defaults, SettingsEdit{"safety.level", true, false, "none"}));
  CHECK_FALSE(edit_behaviour(from_defaults, SettingsEdit{"safety.level", false, true, {}}));
  CHECK(from_defaults == b);
}

TEST_CASE("settings: each behaviour setting's default and bounds on its page are the core's own") {
  using en::core::Behaviour;
  std::map<std::string, SettingsEdit> defaults;
  for (const SettingsEdit& v : en::shell::behaviour_values(Behaviour{})) defaults[v.key] = v;
  const auto taken = [](const std::string& key, double n) {
    Behaviour b;
    return edit_behaviour(b, SettingsEdit{key, false, false, {}, true, n}) && !en::core::check_behaviour(b);
  };
  const auto described = nlohmann::json::parse(en::overlay::settings_description());
  std::size_t seen = 0;
  for (const auto& d : described.at("settings")) {
    const auto held = defaults.find(d.at("key").get<std::string>());
    if (held == defaults.end()) continue;
    CAPTURE(held->first);
    ++seen;
    if (held->second.is_text) {
      CHECK(d.at("type") == "choice");
      CHECK(d.at("default") == held->second.text);
      for (const auto& c : d.at("choices")) {
        Behaviour b;
        CHECK(edit_behaviour(b, SettingsEdit{held->first, true, false, c.at("value").get<std::string>()}));
      }
      continue;
    }
    if (!held->second.is_number) {
      CHECK(d.at("type") == "bool");
      CHECK(d.at("default") == held->second.flag);
      continue;
    }
    const double lo = d.at("min").get<double>(), hi = d.at("max").get<double>(), step = d.at("step").get<double>();
    CHECK(d.at("default").get<double>() == held->second.number);
    CHECK(taken(held->first, lo));
    CHECK(taken(held->first, hi));
    CHECK_FALSE(taken(held->first, lo - step));
    CHECK_FALSE(taken(held->first, hi + step));
  }
  // Pacing's eight, the pools' limit, Speaking up's six, the two switches for people without a body, Reactions' forty,
  // Conversation's seven, Awareness's four, Interface's switches for the labels, a person's own menu, the game's
  // answers, buying on the screen beside them and the game's own talks, and the fight lines' switch; the light check's
  // switch has no row yet.
  CHECK(seen == 74);
}

TEST_CASE("settings: an empty model name shows the title the job then has (GraceUI D448)") {
  const nlohmann::json rows = nlohmann::json::parse(en::overlay::settings_description())["settings"];
  int seen = 0;
  for (const auto& row : rows) {
    const std::string key = row["key"];
    const std::size_t end = key.rfind(".model");
    if (key.rfind("slots.", 0) != 0 || end == std::string::npos) continue;
    ++seen;
    CHECK(row["example"].get<std::string>() == en::llm::job_title(std::string_view(key).substr(6, end - 6)));
  }
  CHECK(seen == 5);
}

TEST_CASE("settings: the Combat lines card's batches per session, a behaviour key of whole numbers") {
  using en::core::Behaviour;
  CHECK(is_behaviour_key("pools.max_jobs_per_session"));
  CHECK_FALSE(is_behaviour_key("pools"));
  CHECK_FALSE(is_behaviour_key("pools.prebake"));
  Behaviour b;
  CHECK(edit_behaviour(b, SettingsEdit{"pools.max_jobs_per_session", false, false, {}, true, 120.0}));
  CHECK(b.pools.max_jobs_per_session == 120);
  CHECK(edit_behaviour(b, SettingsEdit{"pools.max_jobs_per_session", false, false, {}, true, 0.0}));
  CHECK(b.pools.max_jobs_per_session == 0);  // 0 turns the pools off (NPC §9.5)
  // Not a whole number, below 0, or not a number: false, and nothing changed.
  const Behaviour before = b;
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"pools.max_jobs_per_session", false, false, {}, true, 2.5}));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"pools.max_jobs_per_session", false, false, {}, true, -10.0}));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"pools.max_jobs_per_session", true, false, "60"}));
  CHECK_FALSE(edit_behaviour(b, SettingsEdit{"pools.max_jobs_per_session", false, true, {}}));
  CHECK(b == before);
  // Above its bounds: taken here and refused by the core's check, by its key.
  CHECK(edit_behaviour(b, SettingsEdit{"pools.max_jobs_per_session", false, false, {}, true, 601.0}));
  CHECK(en::core::check_behaviour(b) == std::optional<std::string>("pools.max_jobs_per_session"));
  // Written to settings.toml as a whole number, and read back.
  const auto written =
      edit_settings("schema = 2\n", {SettingsEdit{"pools.max_jobs_per_session", false, false, {}, true, 30.0}}, false);
  REQUIRE(written.ok);
  CHECK(parse_settings(written.text, false).settings.behaviour.pools.max_jobs_per_session == 30);
}

TEST_CASE("settings: overlay.connect is GraceUI's connect, a boolean; overlay holds no other key") {
  LoadedSettings s = parse_settings("overlay = { connect = true }\n", false);
  CHECK_FALSE(s.refused);
  CHECK(s.settings.overlay_connect);
  CHECK(s.notes.empty());
  s = parse_settings("overlay = { connect = \"yes\" }\n", false);
  CHECK(s.refused);
  s = parse_settings("overlay = { connect = true, hooks = true }\n", false);
  CHECK(s.refused);
  s = parse_settings("debug = { panel = 1 }\n", false);
  CHECK(s.refused);
}

TEST_CASE("settings: a problem refuses the whole file, worded without its values") {
  for (const char* text : {"enabled = \"yes\"\n", "debug = { log_level = \"loud\" }\n", "colour = 3\n",
                           "schema = 3\n", "gal = { copy = \"dma\", speed = 2 }\n", "debug = 1\n",
                           "enabled = [1, }]\n", "this is = not toml = at all\n"}) {
    INFO(text);
    const LoadedSettings s = parse_settings(text, false);
    CHECK(s.refused);
    REQUIRE_FALSE(s.problems.empty());
    CHECK(s.settings.enabled);  // the defaults
    for (const SettingsProblem& p : s.problems) {
      CHECK(p.problem.find("loud") == std::string::npos);
      CHECK(p.problem.find("dma") == std::string::npos);
    }
  }
  const LoadedSettings big = parse_settings(std::string(kMaxSettingsBytes + 1, '#'), false);
  CHECK(big.refused);
}

TEST_CASE("settings: the probe table only in a probe build") {
  const char* text = R"(probe = { round = "read", settle_s = 3, fault_group = "world", fault_every = 5 }
)";
  const LoadedSettings release = parse_settings(text, false);
  CHECK(release.refused);
  REQUIRE(release.problems.size() == 1);
  CHECK(release.problems[0].where == "probe");
  const LoadedSettings probe = parse_settings(text, true);
  REQUIRE_FALSE(probe.refused);
  CHECK(probe.settings.probe.round == ProbeRound::Read);
  CHECK(probe.settings.probe.settle_s == 3);
  CHECK(probe.settings.probe.fault_group == en::proto::Group::World);
  CHECK(probe.settings.probe.fault_every == 5);
  CHECK(parse_settings("probe = { settle_s = 121 }\n", true).refused);
  const LoadedSettings quiet = parse_settings("probe = { quiet_from_s = 8, quiet_s = 40 }\n", true);
  REQUIRE_FALSE(quiet.refused);
  CHECK(quiet.settings.probe.quiet_from_s == 8);
  CHECK(quiet.settings.probe.quiet_s == 40);
  const LoadedSettings thrown =
      parse_settings("probe = { throw_in = \"core\", throw_after_s = 9, throw_times = 2 }\n", true);
  REQUIRE_FALSE(thrown.refused);
  CHECK(thrown.settings.probe.throw_in == ProbeThrow::Core);
  CHECK(thrown.settings.probe.throw_after_s == 9);
  CHECK(thrown.settings.probe.throw_times == 2);
  CHECK(parse_settings("probe = { throw_in = \"store\" }\n", true).refused);
  // The read-only round (Lodestar's L5): a probe build's too, and a word of its own.
  const LoadedSettings read = parse_settings("probe = { round = \"read\", settle_s = 1 }\n", true);
  REQUIRE_FALSE(read.refused);
  CHECK(read.settings.probe.round == ProbeRound::Read);
  CHECK(std::string(to_string(read.settings.probe.round)) == "read");
  CHECK(parse_settings("probe = { round = \"read\" }\n", false).refused);
  CHECK(parse_settings("probe = { round = \"write\" }\n", true).refused);
  // R1 was retired (O106): its word and its own keys are refused as any unknown one is.
  const LoadedSettings r1 = parse_settings("probe = { round = \"r1\" }\n", true);
  CHECK(r1.refused);
  REQUIRE(r1.problems.size() == 1);
  CHECK(r1.problems[0].where == "probe.round");
  CHECK(r1.settings.probe.round == ProbeRound::None);
  CHECK(parse_settings("probe = { register = \"auto\" }\n", true).refused);
  CHECK(parse_settings("probe = { object_size = 0x400 }\n", true).refused);
}

TEST_CASE("settings: the pages' edits, written over an accepted file and never over a refused one") {
  using en::shell::SettingsEdit;
  const std::vector<SettingsEdit> level{SettingsEdit{"debug.log_level", true, false, "debug"}};
  // No file yet: one of EldenNet's own, schema 2 and the edit.
  auto made = en::shell::edit_settings("", level, false);
  REQUIRE(made.ok);
  CHECK(made.text.find("schema = 2") != std::string::npos);
  auto read = en::shell::parse_settings(made.text, false);
  CHECK_FALSE(read.refused);
  CHECK(read.settings.log_level == en::shell::LogLevel::Debug);

  // A file of the player's: its other keys and the later increments' tables kept, an inline table edited in place.
  const std::string mine =
      "schema = 2\nenabled = true\ndebug = { panel = true, record_sessions = true }\n"
      "features = { chat = true }\n[pacing]\ngap_s = 2.5\n";
  const std::vector<SettingsEdit> two{SettingsEdit{"debug.log_level", true, false, "warn"},
                                      SettingsEdit{"debug.panel", false, false, {}}};
  auto edited = en::shell::edit_settings(mine, two, false);
  REQUIRE(edited.ok);
  read = en::shell::parse_settings(edited.text, false);
  REQUIRE_FALSE(read.refused);
  CHECK(read.settings.log_level == en::shell::LogLevel::Warn);
  CHECK_FALSE(read.settings.debug_panel);
  CHECK(read.settings.record_sessions);
  CHECK(read.settings.enabled);
  CHECK(edited.text.find("chat = true") != std::string::npos);
  CHECK(edited.text.find("gap_s = 2.5") != std::string::npos);

  // Never over a file the parse refuses, nor into a key that is not a table's, nor to a file the parse would refuse.
  auto refused = en::shell::edit_settings("schema = 2\ndebug = { log_level = \"loud\" }\n", level, false);
  CHECK_FALSE(refused.ok);
  CHECK(refused.why == "refused");
  CHECK(en::shell::edit_settings("enabled = true\n", {SettingsEdit{"enabled.on", false, true, {}}}, false).why ==
        "not_a_table");
  CHECK(en::shell::edit_settings("", {SettingsEdit{"debug.colour", true, false, "red"}}, false).why ==
        "result_refused");
  CHECK(en::shell::edit_settings("", {SettingsEdit{"schema", false, true, {}}}, false).why == "unknown_key");
}

TEST_CASE("settings: EldenNet itself, turned off and on from Settings › General (PAGES §4.5)") {
  // The one key outside every table: in the file's own place when it is there, else before the first table, where a
  // line after it would belong to that table.
  const SettingsEdit off{"enabled", false, false, {}}, on{"enabled", false, true, {}};
  const std::string mine = "schema = 2\n\n# The setup is done.\n[setup]\ndone = true\n";
  const auto first = edit_settings(mine, {off}, false);
  REQUIRE(first.ok);
  CAPTURE(first.text);
  CHECK(first.text.find("enabled = false") < first.text.find("[setup]"));
  CHECK(first.text.find("# The setup is done.") != std::string::npos);
  const auto read = en::shell::parse_settings(first.text, false);
  CHECK(read.problems.empty());
  CHECK_FALSE(read.settings.enabled);
  CHECK(read.settings.setup_done);
  const auto again = edit_settings(first.text, {on}, false);
  REQUIRE(again.ok);
  CHECK(again.text.find("enabled = false") == std::string::npos);
  CHECK(en::shell::parse_settings(again.text, false).settings.enabled);
  // A player's own line of it, with its comment, and no file at all.
  const auto kept = edit_settings("schema = 2\nenabled = true  # mine\n", {off}, false);
  REQUIRE(kept.ok);
  CHECK(kept.text == "schema = 2\nenabled = false  # mine\n");
  const auto made = edit_settings("", {off}, false);
  REQUIRE(made.ok);
  CHECK_FALSE(en::shell::parse_settings(made.text, false).settings.enabled);
  // Whatever a page shows, the file takes: every one of page_values' keys, written into a file of its own.
  for (const SettingsEdit& e : en::shell::page_values(en::shell::Settings{})) {
    CAPTURE(e.key);
    const auto one = edit_settings("schema = 2\n", {e}, false);
    CHECK(one.why == "");
    CHECK(one.ok);
  }
}

TEST_CASE("settings: chat, the chat box's size, width, rows, text size, ground and times (proposal 0012 §3.6)") {
  const ChatBoxSettings defaults = parse_settings("", false).settings.chat;
  CHECK(defaults == ChatBoxSettings{100, 35, 6, 10, 80, true});
  LoadedSettings s =
      parse_settings("[chat]\nsize = 125\nwidth = 60\nrows = 12\ntext_size = 17\nopacity = 90\ntimes = false\n", false);
  CHECK_FALSE(s.refused);
  CHECK(s.settings.chat == ChatBoxSettings{125, 60, 12, 17, 90, false});
  CHECK(parse_settings("chat = { width = 20, rows = 2, opacity = 60, text_size = \"small\" }\n", false).settings.chat ==
        ChatBoxSettings{100, 20, 2, 9, 60, true});
  // The words that stood there before the numbers (the owner, 2027-01-01) are still read, as what they were.
  CHECK(parse_settings("chat = { text_size = \"medium\" }\n", false).settings.chat.text_size == 10);
  CHECK(parse_settings("chat = { text_size = \"large\" }\n", false).settings.chat.text_size == 12);
  CHECK_FALSE(parse_settings("", false).settings.chat.stay);  // gone with the line sent, unless the player says so
  CHECK(parse_settings("chat = { stay = true }\n", false).settings.chat.stay);
  for (const char* text :
       {"chat = { size = 49 }\n", "chat = { size = 205 }\n", "chat = { width = 19 }\n", "chat = { width = 71 }\n",
        "chat = { rows = 1 }\n", "chat = { rows = 17 }\n", "chat = { rows = 6.5 }\n", "chat = { opacity = 59 }\n",
        "chat = { opacity = 96 }\n", "chat = { text_size = \"huge\" }\n", "chat = { text_size = 4 }\n",
        "chat = { text_size = 21 }\n", "chat = { text_size = 9.5 }\n", "chat = { times = \"on\" }\n",
        "chat = { stay = 1 }\n", "chat = { place = 1 }\n", "chat = 3\n"}) {
    CAPTURE(text);
    CHECK(parse_settings(text, false).refused);
  }
  // The pages' edits go to the file as the parse reads them back; the features' chat switch is another table's.
  const auto written = edit_settings("schema = 2\nfeatures = { chat = true }\n",
                                     {SettingsEdit{"chat.width", false, false, {}, true, 55.0},
                                      SettingsEdit{"chat.text_size", false, false, {}, true, 9.0},
                                      SettingsEdit{"chat.times", false, false, {}, false, 0}},
                                     false);
  REQUIRE(written.ok);
  CHECK(written.text.find("width = 55\n") != std::string::npos);
  CHECK(written.text.find("size = 100\n") != std::string::npos);  // beside it from now on
  const LoadedSettings back = parse_settings(written.text, false);
  CHECK_FALSE(back.refused);
  CHECK(back.settings.chat == ChatBoxSettings{100, 55, 6, 9, 80, false});
  CHECK(back.settings.behaviour.features.chat);
  // A word written over by its number, in a file of before the numbers.
  const auto renewed = edit_settings("[chat]\ntext_size = \"large\"\n",
                                     {SettingsEdit{"chat.text_size", false, false, {}, true, 13.0}}, false);
  REQUIRE(renewed.ok);
  CHECK(parse_settings(renewed.text, false).settings.chat.text_size == 13);
  // A width of before the size (the owner, 2027-01-01) is three quarters of itself, and taken over once by any edit.
  const char* old = "[chat]\nwidth = 46\nrows = 8\n";
  CHECK(parse_settings(old, false).settings.chat == ChatBoxSettings{100, 35, 8, 10, 80, true});
  CHECK(parse_settings("chat = { width = 22 }\n", false).settings.chat.width == 20);  // never under its least
  const auto moved = edit_settings(old, {SettingsEdit{"debug.panel", false, true, {}, false, 0}}, false);
  REQUIRE(moved.ok);
  CHECK(parse_settings(moved.text, false).settings.chat == ChatBoxSettings{100, 35, 8, 10, 80, true});
  const auto again = edit_settings(moved.text, {SettingsEdit{"chat.width", false, false, {}, true, 50.0}}, false);
  REQUIRE(again.ok);
  CHECK(parse_settings(again.text, false).settings.chat == ChatBoxSettings{100, 50, 8, 10, 80, true});
  const auto rows =
      edit_settings("[chat]\nrows = 8\n", {SettingsEdit{"chat.rows", false, false, {}, true, 9.0}}, false);
  REQUIRE(rows.ok);
  CHECK(rows.text.find("size") == std::string::npos);  // no width of the player's: nothing to take over
}

TEST_CASE("settings: where the player left the chat box, settings.toml's alone (proposal 0012 §3.9)") {
  const ChatBoxSettings defaults = parse_settings("", false).settings.chat;
  CHECK(defaults.x == 0.5f);
  CHECK(defaults.y == 0.5f);
  CHECK(kChatAttachX[defaults.attach_x] == "centre");
  CHECK(kChatAttachY[defaults.attach_y] == "bottom");
  LoadedSettings s = parse_settings(
      "[chat]\nx = 0.25\ny = 1\nattach_x = \"free\"\nattach_y = \"top\"\nsize = 100\nwidth = 30\n", false);
  CHECK_FALSE(s.refused);
  CHECK(s.settings.chat.x == 0.25f);
  CHECK(s.settings.chat.y == 1.0f);
  CHECK(kChatAttachX[s.settings.chat.attach_x] == "free");
  CHECK(kChatAttachY[s.settings.chat.attach_y] == "top");
  CHECK(s.settings.chat.width == 30);
  for (const char* text : {"chat = { x = -0.1 }\n", "chat = { x = 1.5 }\n", "chat = { y = \"low\" }\n",
                           "chat = { attach_x = \"middle\" }\n", "chat = { attach_y = \"centre\" }\n",
                           "chat = { attach_x = 1 }\n", "chat = { y = nan }\n"}) {
    CAPTURE(text);
    CHECK(parse_settings(text, false).refused);
  }
  // The DLL's edits when the player lets go of the box: fractions as numbers, the edges as words; read back the same.
  const auto written = edit_settings("schema = 2\n",
                                     {SettingsEdit{"chat.x", false, false, {}, true, 0.3125},
                                      SettingsEdit{"chat.y", false, false, {}, true, 1.0},
                                      SettingsEdit{"chat.attach_x", true, false, "left", false, 0},
                                      SettingsEdit{"chat.attach_y", true, false, "free", false, 0}},
                                     false);
  REQUIRE(written.ok);
  const LoadedSettings back = parse_settings(written.text, false);
  CHECK_FALSE(back.refused);
  CHECK(back.settings.chat.x == 0.3125f);
  CHECK(back.settings.chat.y == 1.0f);
  CHECK(kChatAttachX[back.settings.chat.attach_x] == "left");
  CHECK(kChatAttachY[back.settings.chat.attach_y] == "free");
}

TEST_CASE("settings: Floating Text's size, height, names and boldness, within their bounds, and back from the pages' edits "
          "(O257)") {
  CHECK(parse_settings("", false).settings.floating == FloatingSettings{});
  const LoadedSettings s = parse_settings("[floating]\nsize = 150\nheight = -0.5\nname = true\nbold = true\n", false);
  REQUIRE(s.problems.empty());
  CHECK(s.settings.floating == FloatingSettings{150, -0.5f, true, true});
  CHECK(parse_settings("floating = { height = 1 }\n", false).settings.floating.height == 1.0f);  // a whole number too
  for (const char* wrong : {"size = 74", "size = 201", "size = 99.5", "size = true", "height = 2.1", "height = -1.01",
                            "height = \"high\"", "height = nan", "name = 1", "bold = \"yes\"", "colour = \"red\""}) {
    CAPTURE(wrong);
    const LoadedSettings r = parse_settings(std::string("[floating]\n") + wrong + "\n", false);
    CHECK(r.refused);
    REQUIRE(r.problems.size() == 1);
    CHECK(r.problems[0].where.rfind("floating.", 0) == 0);
    CHECK(r.settings.floating == FloatingSettings{});
  }
  const auto edited = edit_settings("[chat]\nsize = 100\nwidth = 30\n",
                                    {SettingsEdit{"floating.size", false, false, {}, true, 125.0},
                                     SettingsEdit{"floating.height", false, false, {}, true, 0.3},
                                     SettingsEdit{"floating.name", false, true, {}, false, 0},
                                     SettingsEdit{"floating.bold", false, true, {}, false, 0}},
                                    false);
  REQUIRE(edited.ok);
  const LoadedSettings back = parse_settings(edited.text, false);
  REQUIRE(back.problems.empty());
  CHECK(back.settings.floating == FloatingSettings{125, 0.3f, true, true});
  CHECK(back.settings.chat.width == 30);
  // The pages show them as the file has them: a height's tenth is a tenth.
  for (const SettingsEdit& e : page_values(back.settings)) {
    if (e.key == "floating.height") CHECK(e.number == 0.3);
  }
}

TEST_CASE("settings: when the screen beside somebody shows, and back from the pages' edit (proposal 0024 §4)") {
  CHECK(kOffersScreen[parse_settings("", false).settings.offers_screen] == "key");
  // What a file of before says: with the chat box. It is with its key now, and no fault of the file's.
  const LoadedSettings before = parse_settings("[offers]\nscreen = \"talk\"\nsize = 75\n", false);
  CHECK(before.problems.empty());
  CHECK(kOffersScreen[before.settings.offers_screen] == "key");
  CHECK(before.settings.offers_size == 75);
  for (std::size_t i = 0; i < kOffersScreen.size(); ++i) {
    const LoadedSettings s = parse_settings("[offers]\nscreen = \"" + std::string(kOffersScreen[i]) + "\"\n", false);
    REQUIRE(s.problems.empty());
    CHECK(s.settings.offers_screen == i);
  }
  for (const char* wrong : {"screen = \"always\"", "screen = true", "window = \"near\"", "size = 49", "size = 201",
                            "size = \"large\"", "faces_me = 1"}) {
    CAPTURE(std::string(wrong));
    const LoadedSettings s = parse_settings(std::string("[offers]\n") + wrong + "\n", false);
    CHECK(s.refused);
    CHECK(kOffersScreen[s.settings.offers_screen] == "key");
  }
  const auto edited = edit_settings("", {SettingsEdit{"offers.screen", true, false, "never", false, 0}}, false);
  REQUIRE(edited.ok);
  CHECK(kOffersScreen[parse_settings(edited.text, false).settings.offers_screen] == "never");
  CHECK_FALSE(is_behaviour_key(kOffersKey));  // the surfaces' own
  // Its size (the owner, 2027-01-01): per cent of its own in the world.
  CHECK(parse_settings("", false).settings.offers_size == 100);
  const auto sized = edit_settings("", {SettingsEdit{"offers.size", false, false, {}, true, 75}}, false);
  REQUIRE(sized.ok);
  CHECK(parse_settings(sized.text, false).settings.offers_size == 75);
  CHECK(parse_settings("[offers]\nscreen = \"near\"\nsize = 200\n", false).settings.offers_size == 200);
  CHECK_FALSE(is_behaviour_key(kOffersSizeKey));
  // And whether it turns to the player wherever they stand (the owner, 2027-01-02).
  CHECK(parse_settings("", false).settings.offers_faces_me);
  const auto faces = edit_settings("", {SettingsEdit{"offers.faces_me", false, false, {}, false, 0}}, false);
  REQUIRE(faces.ok);
  CHECK_FALSE(parse_settings(faces.text, false).settings.offers_faces_me);
  CHECK_FALSE(is_behaviour_key(kOffersFacesKey));
}

TEST_CASE("settings: the spoken voices, on once a server is given, and back from the pages' edits (O260)") {
  CHECK(parse_settings("", false).settings.voice.on);
  CHECK(parse_settings("", false).settings.voice.server.empty());
  CHECK_FALSE(parse_settings("[voice]\non = false\n", false).settings.voice.on);
  CHECK(parse_settings("", false).settings.voice.own);
  const LoadedSettings s = parse_settings(
      "[voice]\non = true\nserver = \"localhost:7860\"\nvolume = 55\neveryone = \"harbour\"\nmodel = \"m\"\n"
      "own = false\n",
      false);
  REQUIRE(s.problems.empty());
  CHECK(s.settings.voice == VoiceSettings{true, "localhost:7860", 55, "harbour", "m", false});
  for (const std::string& wrong : {std::string("on = 1"), std::string("own = \"no\""), std::string("volume = 101"), std::string("server = 7860"),
                                   "server = \"" + std::string(201, 'x') + "\"", std::string("everyone = \"a\\nb\""),
                                   std::string("colour = \"red\"")}) {
    CAPTURE(wrong);
    const LoadedSettings r = parse_settings("[voice]\n" + wrong + "\n", false);
    CHECK(r.refused);
    REQUIRE(r.problems.size() == 1);
    CHECK(r.problems[0].where.rfind("voice.", 0) == 0);
    CHECK(r.settings.voice == VoiceSettings{});
  }
  std::vector<SettingsEdit> edits;
  for (const SettingsEdit& e : page_values(s.settings)) {
    if (e.key.rfind("voice.", 0) == 0) edits.push_back(e);
  }
  CHECK(edits.size() == 6);
  const auto edited = edit_settings("[chat]\nsize = 100\nwidth = 30\n", edits, false);
  REQUIRE(edited.ok);
  CHECK(parse_settings(edited.text, false).settings.voice == s.settings.voice);
  VoiceSettings by_edits;
  for (const SettingsEdit& e : edits) CHECK(voice_edit(by_edits, e));
  CHECK(by_edits == s.settings.voice);
  CHECK_FALSE(voice_edit(by_edits, SettingsEdit{"voice.volume", false, false, {}, true, 101}));
  CHECK_FALSE(voice_edit(by_edits, SettingsEdit{"voice.server", true, false, std::string(201, 'x'), false, 0}));
  CHECK_FALSE(voice_edit(by_edits, SettingsEdit{"voice.colour", true, false, "red", false, 0}));
  CHECK_FALSE(voice_edit(by_edits, SettingsEdit{"voice.own", true, false, "yes", false, 0}));
  CHECK(by_edits == s.settings.voice);
}

TEST_CASE("settings: encyclopedia.whole, the whole book's switch: read, refused when it is no boolean, and written") {
  CHECK_FALSE(Settings{}.book_whole);
  const LoadedSettings s = parse_settings("schema = 2\n[encyclopedia]\nwhole = true\n", false);
  CHECK_FALSE(s.refused);
  CHECK(s.settings.book_whole);
  for (const char* bad : {"[encyclopedia]\nwhole = \"yes\"\n", "[encyclopedia]\nopen = true\n", "encyclopedia = true\n"}) {
    INFO(bad);
    CHECK(parse_settings(bad, false).refused);
  }
  const SettingsEdit on{"encyclopedia.whole", false, true, {}, false, 0};
  const EditedSettings e = edit_settings("schema = 2\n[chat]\nwidth = 50\n", {on}, false);
  REQUIRE(e.ok);
  CHECK(parse_settings(e.text, false).settings.book_whole);
}

TEST_CASE("settings: setup.done, First light's mark: read, refused when it is no boolean, and written beside the rest") {
  CHECK_FALSE(Settings{}.setup_done);
  const LoadedSettings s = parse_settings("schema = 2\n[setup]\ndone = true\n", false);
  CHECK_FALSE(s.refused);
  CHECK(s.settings.setup_done);
  for (const char* bad : {"[setup]\ndone = 1\n", "[setup]\nfinished = true\n", "setup = true\n"}) {
    INFO(bad);
    CHECK(parse_settings(bad, false).refused);
  }
  const EditedSettings e =
      edit_settings("schema = 2\n[chat]\nsize = 100\nwidth = 50\n", {SettingsEdit{"setup.done", false, true, {}, false, 0}},
                    false);
  REQUIRE(e.ok);
  const LoadedSettings back = parse_settings(e.text, false);
  CHECK(back.settings.setup_done);
  CHECK(back.settings.chat.width == 50);
}

TEST_CASE("settings: what changed by hand between two readings of the file, each key with its value now") {
  const auto read = [](std::string_view text) {
    const LoadedSettings s = parse_settings(text, false);
    REQUIRE_FALSE(s.refused);
    return s.settings;
  };
  const Settings before = read("schema = 2\n[chat]\nrows = 8\n[debug]\nlog_level = \"info\"\n");
  CHECK(changed_by_hand(before, before).empty());
  // A list of allowances with nothing in it says nothing, and the pages write none back.
  CHECK(changed_by_hand(before, read("schema = 2\n[chat]\nrows = 8\n[debug]\nlog_level = \"info\"\n"
                                     "[allow.\"card:reed_cutter\"]\n"))
            .empty());
  const Settings now = read("schema = 2\n[chat]\nrows = 10\n[debug]\nlog_level = \"debug\"\n[journey]\npictures = 120\n"
                            "[features]\ncallout = false\n");
  std::vector<std::string> keys;
  for (const SettingsEdit& e : changed_by_hand(before, now)) {
    keys.push_back(e.key);
    if (e.key == "chat.rows") CHECK((e.is_number && e.number == 10));
    if (e.key == "debug.log_level") CHECK((e.is_text && e.text == "debug"));
    if (e.key == "journey.pictures") CHECK((e.is_number && e.number == 120));
    if (e.key == "features.callout") CHECK((!e.is_number && !e.is_text && !e.flag));
  }
  std::sort(keys.begin(), keys.end());
  CHECK(keys == std::vector<std::string>{"chat.rows", "debug.log_level", "features.callout", "journey.pictures"});
  // A line taken out goes back to its default, and what has no page (overlay.connect) waits for the next start.
  const std::vector<SettingsEdit> back =
      changed_by_hand(now, read("schema = 2\nenabled = false\noverlay = { connect = false }\n"));
  CHECK(back.size() == 5);
  int off = 0;
  for (const SettingsEdit& e : back) {
    CHECK(e.key != "overlay.connect");
    if (e.key == "enabled" && !e.flag) ++off;
  }
  CHECK(off == 1);
}

TEST_CASE("settings: memory.search_model, one of two words, written back as one (O284)") {
  CHECK_FALSE(parse_settings("", false).settings.bigger_search);
  CHECK(parse_settings("[memory]\nsearch_model = \"bigger\"\n", false).settings.bigger_search);
  CHECK_FALSE(parse_settings("memory = { search_model = \"small\" }\n", false).refused);
  for (const char* wrong : {"memory = { search_model = \"huge\" }\n", "memory = { search_model = true }\n",
                            "memory = { model = \"small\" }\n"}) {
    CHECK(parse_settings(wrong, false).refused);
  }
  const auto written = edit_settings("schema = 2\n", {SettingsEdit{"memory.search_model", true, false, "bigger", false, 0}}, false);
  REQUIRE(written.ok);
  const Settings back = parse_settings(written.text, false).settings;
  CHECK(back.bigger_search);
  const auto by_hand = changed_by_hand(back, Settings{});
  REQUIRE(by_hand.size() == 1);
  CHECK(by_hand[0].key == "memory.search_model");
  CHECK(by_hand[0].text == "small");
}

TEST_CASE("settings: journey.pictures, a whole number from 10 to 2000, written back as one (S14.3.e)") {
  CHECK(parse_settings("", false).settings.journey_pictures == 300);
  LoadedSettings s = parse_settings("journey = { pictures = 120 }\n", false);
  CHECK_FALSE(s.refused);
  CHECK(s.settings.journey_pictures == 120);
  for (const char* text : {"journey = { pictures = 9 }\n", "journey = { pictures = 2001 }\n",
                           "journey = { pictures = 120.0 }\n", "journey = { pictures = \"120\" }\n",
                           "journey = { limit = 120 }\n"}) {
    CAPTURE(text);
    CHECK(parse_settings(text, false).refused);
  }
  // The pages' edit, a number, goes to the file as a whole number, which reads back; a range's too.
  const auto written = edit_settings("schema = 2\n", {SettingsEdit{"journey.pictures", false, false, {}, true, 500.0},
                                                       SettingsEdit{"range.talk_m", false, false, {}, true, 12.0}},
                                     false);
  REQUIRE(written.ok);
  CHECK(written.text.find("pictures = 500\n") != std::string::npos);
  const LoadedSettings back = parse_settings(written.text, false);
  CHECK_FALSE(back.refused);
  CHECK(back.settings.journey_pictures == 500);
  CHECK(back.settings.behaviour.range.talk_m == 12.0f);
  CHECK(edit_settings("schema = 2\n", {SettingsEdit{"journey.pictures", false, false, {}, true, 500.5}}, false).why ==
        "result_refused");
}
