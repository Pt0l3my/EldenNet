// identity/speech.toml (speech_table.hpp; NPC §1.3; DESIGN §7.5): its precedence, `[default]`, the lints of equal
// specificity, and the shipped file. All rows, ranges and words here are invented, but the shipped file's.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/speech_table.hpp"
#include "who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

std::vector<PersonaRow> rows() {
  PersonaRow r;
  r.id = "wren";
  r.npc_params.push_back(NpcParamRow{4100, "default", 0, true, "", "", ""});
  r.npc_params.push_back(NpcParamRow{4101, "summon", 0, false, "", "", ""});
  return {r};
}

proto::Expected<SpeechTable, std::vector<ContentError>> table(const std::string& text,
                                                              std::vector<ContentError>* warnings = nullptr) {
  std::vector<ContentError> w;
  return SpeechTable::parse(ContentFile{"identity/speech.toml", text, ContentOrigin::Shipped}, rows(),
                            warnings != nullptr ? *warnings : w);
}

constexpr const char* kTable = R"toml(schema = 1
[default]
perceivable = false
may_speak = false
may_remember = false
[[entry]]
match = { range = [9000, 9999] }
perceivable = true
brief = "a wide family"
[[entry]]
match = { range = [9100, 9199] }
perceivable = true
may_speak = true
brief = "a narrow family"
[[entry]]
match = { param = 9150 }
perceivable = false
[[entry]]
match = { model = 77 }
perceivable = true
hint = "nothing_to_say"
[[entry]]
match = { persona = "wren" }
perceivable = true
may_speak = true
may_remember = true
[[entry]]
match = { persona_row = { persona = "wren", form = "summon" } }
perceivable = true
may_speak = false
may_remember = true
)toml";

}  // namespace

TEST_CASE("speech.toml: the most specific entry wins: persona_row, persona, param, range (narrowest), model") {
  const auto t = table(kTable);
  REQUIRE(t.has_value());
  CHECK(t->find(SpeechKey{"wren", "summon", 9150, 77})->match.kind == SpeechMatch::Kind::PersonaRow);
  CHECK(t->find(SpeechKey{"wren", "default", 9150, 77})->match.kind == SpeechMatch::Kind::Persona);
  CHECK(t->find(SpeechKey{{}, {}, 9150, 77})->match.kind == SpeechMatch::Kind::Param);
  const SpeechEntry* narrow = t->find(SpeechKey{{}, {}, 9120, 77});
  REQUIRE(narrow != nullptr);
  CHECK(narrow->brief == "a narrow family");
  CHECK(t->find(SpeechKey{{}, {}, 9500, 77})->brief == "a wide family");
  const SpeechEntry* model = t->find(SpeechKey{{}, {}, 12, 77});
  REQUIRE(model != nullptr);
  CHECK(model->hint == Hint::NothingToSay);
  CHECK(t->find(SpeechKey{{}, {}, 12, 78}) == nullptr);  // then the caller's base values, or [default]
  CHECK_FALSE(t->fallback().may_speak);
}

TEST_CASE("speech.toml: two entries of equal specificity for the same key are an error") {
  for (const char* clash : {"match = { param = 9150 }\n[[entry]]\nmatch = { param = 9150 }\n",
                            "match = { range = [1, 10] }\n[[entry]]\nmatch = { range = [5, 14] }\n",
                            "match = { model = 3 }\n[[entry]]\nmatch = { model = 3 }\n",
                            "match = { persona = \"wren\" }\n[[entry]]\nmatch = { persona = \"wren\" }\n"}) {
    CAPTURE(clash);
    const auto t = table(std::string("schema = 1\n[[entry]]\n") + clash);
    REQUIRE_FALSE(t.has_value());
    CHECK(has_problem(t.error(), "has the same specificity as entry[0] for the same key"));
  }
  // Ranges of different widths may overlap: the narrowest wins.
  CHECK(table("schema = 1\n[[entry]]\nmatch = { range = [1, 10] }\n[[entry]]\nmatch = { range = [5, 15] }\n"));
}

TEST_CASE("speech.toml: the schema's errors, in fixed words; an unknown persona is a warning") {
  const auto two = table("schema = 1\n[[entry]]\nmatch = { param = 1, model = 2 }\n");
  REQUIRE_FALSE(two.has_value());
  CHECK(has_problem(two.error(),
                    "entry[0].match: must hold exactly one of persona, persona_row, param, range and model"));
  const auto back = table("schema = 1\n[[entry]]\nmatch = { range = [10, 1] }\n");
  REQUIRE_FALSE(back.has_value());
  CHECK(has_problem(back.error(), "entry[0].match.range: must not end before it begins"));
  const auto brief =
      table("schema = 1\n[[entry]]\nmatch = { param = 1 }\nbrief = \"a brief of more than twenty-four\"\n");
  REQUIRE_FALSE(brief.has_value());
  CHECK(has_problem(brief.error(), "entry[0].brief: is longer than 24 characters"));
  const auto form = table("schema = 1\n[[entry]]\nmatch = { persona_row = { persona = \"wren\", form = \"boss\" } }\n");
  REQUIRE_FALSE(form.has_value());
  CHECK(has_problem(form.error(), "persona_row.form: is no form of the persona's rows"));
  std::vector<ContentError> warnings;
  CHECK(table("schema = 1\n[[entry]]\nmatch = { persona = \"nobody\" }\n", &warnings));
  REQUIRE(warnings.size() == 1);
  CHECK(has_problem(warnings, "entry[0].match.persona: names no enabled persona of the pack"));
  const auto key = table("schema = 1\n[[entry]]\nmatch = { param = 1 }\nloud = true\n");
  REQUIRE_FALSE(key.has_value());
  CHECK(has_problem(key.error(), "entry[0]: has an unknown key \"loud\""));
}

TEST_CASE("speech.toml: a character is named by its form alone, a bar's form being \"boss\" (O217)") {
  PersonaRow c;
  c.id = "warden";
  c.character = true;
  c.npc_params.push_back(NpcParamRow{4200, "default", 4200, true, "", "", ""});
  const auto parse = [&](const char* form, std::vector<ContentError>& warnings) {
    const std::string text = "schema = 1\n[[entry]]\nmatch = { " + std::string(form) + " }\nperceivable = true\n"
                             "may_speak = false\nmay_remember = true\n";
    const std::vector<PersonaRow> all = {c};
    return SpeechTable::parse(ContentFile{"identity/speech.toml", text, ContentOrigin::Shipped}, all, warnings);
  };
  std::vector<ContentError> warnings;
  const char* boss = "persona_row = { persona = \"warden\", form = \"boss\" }";
  CHECK_FALSE(parse(boss, warnings).has_value());  // no row of that form, and no bar
  c.bars.push_back(BarRow{999000100, 0, true});
  const auto t = parse(boss, warnings);
  REQUIRE(t.has_value());
  CHECK(warnings.empty());
  REQUIRE(t->find_form("warden", "boss") != nullptr);
  CHECK_FALSE(t->find_form("warden", "boss")->may_speak);
  CHECK(t->find_form("warden", "default") == nullptr);
  CHECK(t->find_form("other", "boss") == nullptr);
  // The whole of it is its own file's to say: an entry naming it so is warned of, and none of its forms finds it.
  const auto whole = parse("persona = \"warden\"", warnings);
  REQUIRE(whole.has_value());
  CHECK(warnings.size() == 1);
  CHECK(whole->find_form("warden", "boss") == nullptr);
}

TEST_CASE("speech.toml: the shipped file loads; its families are mute, its merchants have nothing to say") {
  const Identity id = loaded(builtin_content());
  const SpeechTable& t = id.speech();
  CHECK_FALSE(t.fallback().perceivable);
  const SpeechEntry* troll = t.find(SpeechKey{{}, {}, 46000100, 4000});
  REQUIRE(troll != nullptr);
  CHECK(troll->perceivable);
  CHECK_FALSE(troll->may_speak);
  for (const std::uint32_t row : {32001100u, 32003099u}) {
    const SpeechEntry* merchant = t.find(SpeechKey{{}, {}, row, 0});
    REQUIRE(merchant != nullptr);
    CHECK(merchant->hint == Hint::NothingToSay);
  }
  CHECK(t.find(SpeechKey{{}, {}, 528010500, 0}) == nullptr);  // a talk's number, once taken for a row's: nobody's
  CHECK(t.find(SpeechKey{{}, {}, 0, 8000})->brief == "a ghostly horse");
}
