// The character profiles (NPC §4.5; S13.2.e): the index and the bios, read into the personas' rows and records.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/knowledge.hpp"
#include "en/core/profile.hpp"
#include "en/core/prompt.hpp"
#include "en/core/speech_content.hpp"
#include "en/core/units_lint.hpp"
#include "../identity/who_rig.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::string_view kIndexFile = "tests/scenarios/talk/roster-overrides/identity/characters.toml";
constexpr std::string_view kWarden = "characters/test_tollwarden.toml";
constexpr std::string_view kGlass = "characters/test_glassblower.toml";

std::string fixture(std::string_view path) {
  const std::string text(test_file("tests/scenarios/talk/roster-overrides/" + std::string(path)));
  REQUIRE(!text.empty());
  return text;
}

// The shipped content with the fixture's characters, one of their files changed.
std::vector<ContentFile> with_characters(std::string_view path = {}, std::string_view from = {}, std::string_view to = {}) {
  std::vector<ContentFile> files = builtin_content();
  for (ContentFile& f : files_under("tests/scenarios/talk/roster-overrides/", ContentOrigin::Override)) {
    if (f.path == path) f.text = with_replaced(f.text, from, to);
    files.push_back(std::move(f));
  }
  return files;
}

std::vector<ContentError> errors_of(const std::vector<ContentFile>& files) {
  auto pack = load_content(files);
  return pack ? std::vector<ContentError>{} : pack.error();
}

std::string index_of(std::string_view rows) { return "schema = 1\n" + std::string(rows); }

}  // namespace

TEST_CASE("NPC §4.5: the characters follow the personas in the pack, each a record of one stage with its bio's fields") {
  const ContentPack shipped = pack_of(builtin_content());
  const ContentPack pack = pack_of(with_characters());
  const std::size_t personas = persona_rows(shipped.rows);  // the fixture's index stands in place of the shipped one
  REQUIRE(pack.personas.size() == personas + 2);
  REQUIRE(pack.rows.size() == personas + 2);
  CHECK(pack.hash != shipped.hash);  // a character changes what a prompt holds
  CHECK(std::none_of(pack.others.begin(), pack.others.end(),
                     [](const ContentFile& f) { return f.path.find("characters") != std::string::npos; }));

  const PersonaRow* row = pack.row("test_tollwarden");
  REQUIRE(row != nullptr);
  CHECK(row->character);
  CHECK(row->boss);
  CHECK(row->test_only);
  REQUIRE(row->npc_params.size() == 2);
  CHECK(row->npc_params[1] == NpcParamRow{99000101, "second", 99000100, true, "", "", ""});
  CHECK(row->bars == std::vector<BarRow>{BarRow{999000100, 99000102, true}, BarRow{999000101, 99000102, true}});

  const Persona* w = pack.persona("test_tollwarden");
  REQUIRE(w != nullptr);
  REQUIRE(w->character.has_value());
  CHECK(w->character->brief == "an armoured toll-keeper");
  CHECK(w->character->speech == CharacterSpeech::Barks);
  CHECK(w->character->words_max == 10);
  CHECK_FALSE(w->character->ambient);
  CHECK(w->character->knows == std::vector<std::string>{"Every traveller who has crossed has paid the toll."});
  REQUIRE(w->character->knows_when.size() == 1);
  CHECK(w->character->knows_when[0].when == "knows('castle_fallen')");
  CHECK(w->character->knows_when[0].spoiler == 1);
  CHECK(w->display_name_fallback == "an armoured toll-keeper");  // no label of its own: how others' prompts name it
  CHECK(w->reg == Register::Formal);
  REQUIRE(w->stages.size() == 2);  // his own, and his fight's second part
  CHECK(w->stages[0].id == "base");
  CHECK(w->chat_at(0) == ChatMode::Allowed);
  CHECK(w->state_at(0) == Conscious::Awake);
  CHECK(w->approach_at(0) == Approach::Unknown);  // S3's record of its kind, which fails closed (NPC §5.8)
  CHECK_FALSE(w->away_at(0, "limgrave"));

  const Persona* g = pack.persona("test_glassblower");
  REQUIRE(g != nullptr);
  CHECK(g->display_name_fallback == "the hooded glassblower");
  CHECK(g->character->base == "vulgar_militia");
  CHECK_FALSE(g->character->own_register);
  CHECK(g->reg == Register::Colloquial);
  CHECK(g->reply_words_max == 30);
  // Its greeting's fallback, as a persona's.
  CHECK(g->seed_at(0, "greet").size() == 3);
  CHECK(w->seed_at(0, "greet").empty());
}

TEST_CASE("a character's record for a prompt: its identity on its stage, its ground and allegiance in block 3's fields") {
  const ContentPack pack = pack_of(with_characters());
  const nlohmann::json w = pack.persona("test_tollwarden")->resolved(0);
  CHECK(w["stage"] == nlohmann::json{{"identity", "The keeper of an old toll bridge, who takes the crossing fee from "
                                                  "every traveller."}});
  CHECK(w["private"]["ground"] == "the bridge and its gatehouse");
  CHECK(w["register"] == "formal");
  for (const char* never : {"brief", "identity", "home", "seed", "knows", "knows_when", "deflections", "character"}) {
    CHECK_MESSAGE(!w.contains(never), never);
  }
  const nlohmann::json g = pack.persona("test_glassblower")->resolved(0);
  CHECK(g["private"]["allegiance"] == "no one, since her master died");
  CHECK(g["private"]["ground"] == "undergrowth, caves and lonely paths, lying in wait");  // its base's
  CHECK(g["register"] == "colloquial");
}

TEST_CASE("a fight that turns: a stage of its own that no flag sets, with its road and its own lines (NPC §4.5)") {
  const ContentPack pack = pack_of(with_characters());
  const Persona* w = pack.persona("test_tollwarden");
  REQUIRE(w != nullptr);
  CHECK(w->turn_bar == 999000101);
  REQUIRE(w->stages.size() == 2);
  CHECK(w->stages[1].id == kTurnStage);
  CHECK(w->stages[1].when == "false");
  // The same person at the same place: only the road and the lines are the second part's.
  const nlohmann::json base = w->resolved(0), turned = w->resolved(1);
  CHECK(turned.at("stage").at("identity") == base.at("stage").at("identity"));
  CHECK_FALSE(base.at("stage").contains("road"));
  CHECK(turned.at("stage").at("road").get<std::string>().starts_with("You have thrown the ledger"));
  CHECK(w->seed_at(1, "struck_hard")[0] == "The book is shut!");
  CHECK(w->seed_at(1, "low_hp") == w->seed_at(0, "low_hp"));  // what the second part leaves out stays as it was
  CHECK(w->state_at(1) == Conscious::Awake);
  CHECK(w->chat_at(1) == ChatMode::Allowed);
  // Its bar is one of its own, and it needs its road.
  const auto wrong = [](std::string_view from, std::string_view to, std::string_view words) {
    CHECK_MESSAGE(has_problem(errors_of(with_characters(kWarden, from, to)), words), words);
  };
  wrong("bar = 999000101", "bar = 999000102", "turn.bar: is no bar of this character's row");
  wrong("bar = 999000101\n", "", "turn.bar");
  wrong("road = \"You have thrown", "note = \"You have thrown", "turn.road");
  wrong("[turn.seed]\nstruck_hard", "[turn.seed]\nengaged", "turn.seed: has an unknown key \"engaged\"");
  // A road of its own from the start, as a persona's stage has one: the turn's stands in its place.
  const ContentPack roads =
      pack_of(with_characters(kWarden, "home = \"the bridge", "road = \"You keep the bridge.\"\nhome = \"the bridge"));
  const Persona* r = roads.persona("test_tollwarden");
  REQUIRE(r != nullptr);
  CHECK(r->resolved(0).at("stage").at("road") == "You keep the bridge.");
  CHECK(r->resolved(1).at("stage").at("road") == turned.at("stage").at("road"));
}

TEST_CASE("a character's base card stands where its bio sets nothing, and never over what it sets") {
  const ContentPack pack = pack_of(with_characters());
  const Persona* g = pack.persona("test_glassblower");
  REQUIRE(g != nullptr);
  CHECK(g->reg == Register::Colloquial);
  CHECK(g->character->words_max == 10);
  CHECK(g->character->knows.size() == 4);  // the card's
  const nlohmann::json r = g->resolved(0);
  CHECK(r["private"]["allegiance"] == "no one, since her master died");  // its own
  CHECK(r["private"]["ground"] == "undergrowth, caves and lonely paths, lying in wait");
  CHECK(g->record.at("subjects").size() == 3);  // its own
  // A change of the card's words is a change of the profile's.
  std::vector<ContentFile> files = with_characters();
  std::string card;
  for (const ContentFile& f : files) {
    if (f.path == "archetypes/vulgar_militia.toml") card = f.text;
  }
  REQUIRE_FALSE(card.empty());
  files.push_back(over("archetypes/vulgar_militia.toml", with_replaced(card, "bark_words_max = 10", "bark_words_max = 9")));
  const ContentPack changed = pack_of(files);
  CHECK(changed.persona("test_glassblower")->character->words_max == 9);
  CHECK(changed.persona("test_glassblower")->hash != g->hash);
  CHECK(changed.persona("test_tollwarden")->hash == pack.persona("test_tollwarden")->hash);  // it has no base
}

TEST_CASE("a bio that never speaks holds the seen fields alone, and its stage is mute") {
  const std::string seen =
      "id = \"test_glassblower\"\nschema = 1\nbrief = \"a hooded glassblower\"\nspeech = \"silent\"\npronouns = \"she\"\n"
      "[public]\nsummary = \"A hooded woman at a small furnace.\"\n";
  std::vector<ContentFile> files = with_characters();
  for (ContentFile& f : files) {
    if (f.path == kGlass) f.text = seen;
  }
  const ContentPack pack = pack_of(files);
  const Persona* g = pack.persona("test_glassblower");
  REQUIRE(g != nullptr);
  CHECK(g->character->speech == CharacterSpeech::Silent);
  CHECK(g->chat_at(0) == ChatMode::Mute);
  // A name in what is seen of it stands in its lexicon, as in a bio that speaks (PL6).
  for (ContentFile& f : files) {
    if (f.path == kGlass) f.text = "lexicon = [\"Zorblax\"]\n" + with_replaced(seen, "small furnace", "furnace of Zorblax");
  }
  CHECK(pack_of(files).persona("test_glassblower")->character->lexicon == std::vector<std::string>{"Zorblax"});
  // One field more than what is seen of it, and it is refused.
  for (ContentFile& f : files) {
    if (f.path == kGlass) f.text = "subjects = [\"old glass\"]\n" + seen;
  }
  CHECK(has_problem(errors_of(files), "subjects: a character that never speaks holds the seen fields alone"));
}

TEST_CASE("PL1: what a character's file must hold and may not") {
  const auto wrong = [](std::string_view path, std::string_view from, std::string_view to, std::string_view words) {
    const auto errors = errors_of(with_characters(path, from, to));
    CHECK_MESSAGE(has_problem(errors, words), words);
  };
  wrong(kWarden, "brief = \"an armoured toll-keeper\"\n", "", "brief");
  wrong(kWarden, "brief = \"an armoured toll-keeper\"", "brief = \"Aldous the warden\"", "no name in them");
  wrong(kWarden, "identity = \"The keeper", "role = \"The keeper", "role");
  wrong(kWarden, "pronouns = \"he\"\n", "", "pronouns: a character that speaks must set it");
  wrong(kWarden, "words_max = 10", "words_max = 13", "words_max");
  wrong(kWarden, "id = \"test_tollwarden\"", "id = \"test_other\"", "its row in identity/characters.toml gives");
  wrong(kWarden, "[public]", "[[stages]]\nid = \"base\"\n\n[public]", "is no key of a character");
  wrong(kWarden, "engaged = [\"The toll is due.\", ", "engaged = [", "seed.engaged");
  wrong(kWarden, "spoiler = 1", "spoiler = 4", "knows_when[0].spoiler");
  wrong(kWarden, "honesty = \"truthful:", "honesty = \"open:", "private.honesty");
  wrong(kGlass, "[private]\n", "[private]\nallegiance = \"the guild\"\n", "allegiance: given twice");
  wrong(kGlass, "base = \"vulgar_militia\"", "base = \"Vulgar Militia\"", "base: must be a card's id");
}

TEST_CASE("PL12: a shipped character records how it was drafted and its review") {
  std::vector<ContentFile> files = builtin_content();
  files.push_back({std::string(kCharacterIndexPath),
                   index_of("[[character]]\nid = \"test_glassblower\"\nfile = \"characters/test_glassblower.toml\"\n"),
                   ContentOrigin::Shipped});
  files.push_back({std::string(kGlass), fixture(kGlass), ContentOrigin::Shipped});
  CHECK(has_problem(errors_of(files), "a shipped character must set both (PL12)"));
}

TEST_CASE("PL2: a binding names one key, a verified row its name id, and nothing of another profile's") {
  const std::string index(test_file(kIndexFile));
  const auto wrong = [&](std::string_view from, std::string_view to, std::string_view words) {
    CHECK_MESSAGE(has_problem(errors_of(with_characters(kCharacterIndexPath, from, to)), words), words);
  };
  wrong("{ entity = 990002, verified = true }", "{ entity = 990002, param = 99000203, verified = true }",
        "exactly one of param, entity and bar");
  wrong("{ entity = 990002, verified = true }", "{ verified = true }", "exactly one of param, entity and bar");
  wrong("{ entity = 990002, verified = true }", "{ entity = 990002, form = \"default\" }", "go with a param");
  wrong("{ entity = 990002, verified = true }", "{ entity = 990002, expect_param = 7 }", "goes with a bar");
  wrong("param = 99000200, form = \"default\", expect_name_id = 99000200", "param = 99000200, form = \"default\"",
        "a verified param names its expect_name_id");
  wrong("param = 99000200", "param = 99000101", "a param row of another profile");
  wrong("bar = 999000100", "bar = 7", "bar");
  wrong("bar = 999000100", "bar = 99000102", "character.bindings.bar: is no name's number");
  CHECK_FALSE(has_problem(errors_of(with_characters(kCharacterIndexPath, "bar = 999000100", "bar = 990100")), "bar"));
  wrong("id = \"test_glassblower\"", "id = \"test_tollwarden\"", "not unique among the personas and characters");
  wrong("file = \"characters/test_glassblower.toml\"", "file = \"personas/test_glassblower.toml\"",
        "must be characters/<slug>.toml");
  wrong("file = \"characters/test_glassblower.toml\"", "file = \"characters/test_nobody.toml\"", "character.file");

  // A persona's id and rows are its own.
  const ContentPack shipped = pack_of(builtin_content());
  const auto bound = std::find_if(shipped.rows.begin(), shipped.rows.end(), [](const PersonaRow& r) { return !r.npc_params.empty(); });
  REQUIRE(bound != shipped.rows.end());
  wrong("param = 99000200", "param = " + std::to_string(bound->npc_params[0].param), "a param row of another profile");
  wrong("id = \"test_glassblower\"", "id = \"" + bound->id + "\"", "not unique among the personas and characters");
}

TEST_CASE("disable.toml turns a character off by its id, and names a persona only in its own list") {
  std::vector<ContentFile> files = with_characters();
  files.push_back(over("disable.toml", "characters = [\"test_tollwarden\", \"kale\"]\n"));
  const ContentPack pack = pack_of(files);
  CHECK(pack.disabled_characters == std::vector<std::string>{"test_tollwarden"});
  CHECK(pack.disabled_personas.empty());
  CHECK(pack.persona("test_tollwarden") == nullptr);
  CHECK(pack.persona("test_glassblower") != nullptr);
  CHECK(pack.persona("kale") != nullptr);
  CHECK(has_problem(pack.warnings, "characters[1]: names no character of the index"));
}

// What KN21 finds: the profiles with more lines of their own than a turn can spare.
static std::vector<std::string> crowded(const Knowledge& k) {
  std::vector<std::string> out;
  for (const UnitFinding& f : lint_units(k, {}, {})) {
    if (f.rule == "KN21") out.push_back(describe(f));
  }
  return out;
}

TEST_CASE("what a character knows: its bio's lines every turn, and of its later truths the last four that hold") {
  // Six later truths, the third of them behind the castle; the other five at every state.
  std::string more;
  for (int i = 1; i <= 5; ++i) {
    more += "[[knows_when]]\nwhen = \"true\"\ntext = \"The ledger holds page " + std::to_string(i) + ".\"\n\n";
  }
  const auto files = with_characters(kWarden, "[seed]\n", more + "[seed]\n");
  const ContentPack pack = pack_of(files);
  const auto k = Knowledge::build(pack);
  REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));

  const NpcKnowledge* n = k->knowledge_files().npc("test_tollwarden");
  REQUIRE(n != nullptr);
  REQUIRE(n->segments.size() == 7);
  CHECK(n->segments[0].id == "bio_knows");
  CHECK(n->segments[1].id == "bio_knows_when_0");
  CHECK(n->segments[1].when.source == std::vector<std::string>{"knows('castle_fallen')"});
  CHECK(n->segments[1].spoiler == 1);
  for (const Segment& s : n->segments) {
    CHECK(s.bio);
    CHECK(s.mode == UnitMode::Always);
    CHECK(s.certainty == Certainty::Fact);
    CHECK(n->file_of(s) == kWarden);  // an error in it names the profile
  }
  const NpcKnowledge* g = k->knowledge_files().npc("test_glassblower");
  REQUIRE(g != nullptr);
  CHECK(g->segments.size() == 1);  // what its base card knows

  const auto lines = [&](const char* state) {
    const auto fs = k->fixture(test_file("tests/fixtures/flagstates/" + std::string(state) + ".toml"));
    REQUIRE(fs.has_value());
    std::string out;
    for (const KnowledgeLine& l : k->knowledge_lines(*k->subject("test_tollwarden"), *fs, k->derive(*fs), TurnTalk{})) {
      CHECK_FALSE(l.topic);  // never trimmed
      out += (out.empty() ? "" : " ") + l.id;
    }
    return out;
  };
  // Five hold before the castle falls, and six after: the last four of the file's order show, `knows` before them.
  const std::string last = "bio_knows bio_knows_when_2 bio_knows_when_3 bio_knows_when_4 bio_knows_when_5";
  CHECK(lines("fresh") == last);
  CHECK(lines("after_godrick") == last);

  // KN14 names each truth that falls out, once, at the first state it does: one of five, then one more of six.
  std::vector<LintState> states;
  for (const char* name : {"fresh", "after_godrick"}) {
    states.push_back(LintState{name, *k->fixture(test_file("tests/fixtures/flagstates/" + std::string(name) + ".toml"))});
  }
  std::vector<std::string> unsaid;
  for (const UnitFinding& f : lint_units(*k, states, {})) {
    if (f.rule == "KN14") unsaid.push_back(describe(f));
  }
  REQUIRE(unsaid.size() == 2);
  CHECK(unsaid[0].find("KN14 warn " + std::string(kWarden)) == 0);
  CHECK(unsaid[0].find("knows_when[1]: left out at fresh, where 5 hold and a prompt shows the last 4") != std::string::npos);
  CHECK(unsaid[1].find("knows_when[0]: left out at after_godrick, where 6 hold") != std::string::npos);
  // KN21: `knows` and the six together are more than a turn can spare; as the fixture has them they are not.
  CHECK(crowded(*k) == std::vector<std::string>{"KN21 warn " + std::string(kWarden) + ":0: knows, knows_when: 7 lines " +
                                                "together, and more than 6 leave the talk too little room"});
  const ContentPack plain = pack_of(with_characters());
  const auto as_it_is = Knowledge::build(plain);
  REQUIRE(as_it_is.has_value());
  CHECK(crowded(*as_it_is).empty());
}

TEST_CASE("a character's later truth opens with its criterion, and names no stage of its own") {
  const ContentPack pack = pack_of(with_characters());
  const auto k = Knowledge::build(pack);
  REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
  const auto count = [&](const char* state) {
    const auto fs = k->fixture(test_file("tests/fixtures/flagstates/" + std::string(state) + ".toml"));
    REQUIRE(fs.has_value());
    return k->knowledge_lines(*k->subject("test_tollwarden"), *fs, k->derive(*fs), TurnTalk{}).size();
  };
  CHECK(count("fresh") == 1);
  CHECK(count("after_godrick") == 2);
  const auto staged = Knowledge::build(pack_of(with_characters(kWarden, "knows('castle_fallen')", "since('fallen')")));
  REQUIRE_FALSE(staged.has_value());
  CHECK(has_problem(staged.error(), "a character has no stages"));
  const auto unknown = Knowledge::build(pack_of(with_characters(kWarden, "knows('castle_fallen')", "knows('nowhere')")));
  REQUIRE_FALSE(unknown.has_value());
  CHECK(has_problem(unknown.error(), "characters/test_tollwarden.toml"));  // its own file, not the knowledge folder
}

TEST_CASE("KN8: a character's own lines may speak to it, and are held to every other rule of wording") {
  const auto found = [&](std::string_view text) {
    const auto k = Knowledge::build(pack_of(
        with_characters(kWarden, "Word has come up the road that the castle on the cliffs has fallen.", text)));
    REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
    std::vector<LintState> states;
    for (const char* name : {"fresh", "after_godrick"}) {
      auto fs = k->fixture(test_file("tests/fixtures/flagstates/" + std::string(name) + ".toml"));
      REQUIRE(fs.has_value());
      states.push_back(LintState{name, std::move(*fs)});
    }
    std::string out;
    for (const UnitFinding& f : lint_units(*k, states)) {
      const std::string line = describe(f);
      if (line.find("KN8") != std::string::npos && line.find("test_tollwarden") != std::string::npos) out += line + "\n";
    }
    return out;
  };
  CHECK(found("The castle on the cliffs has fallen, and you keep its last toll.").empty());
  CHECK(found("Zorblax the Younger holds the castle now.").find("a capitalised word") != std::string::npos);
  CHECK(found("The castle on the cliffs still stands.").find("has not happened") != std::string::npos);
}

TEST_CASE("a character may be cut off from the news: its [awareness] says what reaches it, as a persona's stage does") {
  // The warden's later truth waits on the castle's news, which reaches his ground as it reaches anyone's there.
  const auto count = [&](std::string_view hears) {
    const ContentPack pack = pack_of(with_characters(
        kWarden, "home = [\"limgrave\"]\n", "home = [\"limgrave\"]\n" + std::string(hears)));
    CHECK_FALSE(pack.persona("test_tollwarden")->record.at("awareness").contains("hears"));  // on its stage alone
    const auto k = Knowledge::build(pack);
    REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
    const auto fs = k->fixture(test_file("tests/fixtures/flagstates/after_godrick.toml"));
    REQUIRE(fs.has_value());
    return k->knowledge_lines(*k->subject("test_tollwarden"), *fs, k->derive(*fs), TurnTalk{}).size();
  };
  CHECK(count("") == 2);
  CHECK(count("hears = \"all\"\n") == 2);
  CHECK(count("hears = \"none\"\n") == 1);
  CHECK(has_problem(errors_of(with_characters(kWarden, "home = [\"limgrave\"]\n",
                                              "home = [\"limgrave\"]\nhears = \"some\"\n")),
                    "awareness.hears"));
}

TEST_CASE("a character may be one who cannot see: [awareness] sight, a yes or no") {
  const auto with = [](std::string_view sight) {
    return with_characters(kWarden, "home = [\"limgrave\"]\n", "home = [\"limgrave\"]\n" + std::string(sight));
  };
  CHECK(pack_of(with("")).persona("test_tollwarden")->sees());
  CHECK(pack_of(with("sight = true\n")).persona("test_tollwarden")->sees());
  CHECK_FALSE(pack_of(with("sight = false\n")).persona("test_tollwarden")->sees());
  CHECK(has_problem(errors_of(with("sight = \"none\"\n")), "awareness.sight"));
  // And one who tells the living from those who live in death, which nobody does unless it is written.
  CHECK_FALSE(pack_of(with("")).persona("test_tollwarden")->tells_dead());
  CHECK_FALSE(pack_of(with("tells_dead = false\n")).persona("test_tollwarden")->tells_dead());
  CHECK(pack_of(with("tells_dead = true\n")).persona("test_tollwarden")->tells_dead());
  CHECK(has_problem(errors_of(with("tells_dead = \"yes\"\n")), "awareness.tells_dead"));
}

TEST_CASE("a character's prompt: who it is, whom it serves and its ground, and never how others name it") {
  const ContentPack pack = pack_of(with_characters());
  const auto speech = load_speech(pack);
  REQUIRE_MESSAGE(speech.has_value(), (speech ? std::string() : describe(speech.error().front())));
  const auto text_of = [&](const char* id) {
    const nlohmann::json record = pack.persona(id)->resolved(0);
    DialogueContext c;
    c.persona = id;
    c.record = &record;
    const auto r = speech->prompt->report(c);
    REQUIRE(r);
    std::string out;
    for (const auto& m : r->prompt.messages) out += m.joined() + "\n";
    return out;
  };
  const std::string w = text_of("test_tollwarden");
  CHECK(w.find("The keeper of an old toll bridge, who takes the crossing fee from every traveller.") != std::string::npos);
  CHECK(w.find("Your ground: the bridge and its gatehouse.") != std::string::npos);
  CHECK(w.find("Whom you serve:") == std::string::npos);
  CHECK(w.find("an armoured toll-keeper") == std::string::npos);  // its `brief` is for others' prompts
  const std::string g = text_of("test_glassblower");
  CHECK(g.find("Whom you serve: no one, since her master died.") != std::string::npos);
  CHECK(g.find("Your ground: undergrowth, caves") != std::string::npos);
}

TEST_CASE("PL5: a character's own fields are held to the prompts' words") {
  const auto wrong = [](std::string_view from, std::string_view to, std::string_view words) {
    const auto speech = load_speech(pack_of(with_characters(kWarden, from, to)));
    REQUIRE_MESSAGE(!speech.has_value(), words);
    CHECK_MESSAGE(has_problem(speech.error(), words), words);
  };
  wrong("brief = \"an armoured toll-keeper\"", "brief = \"an armoured quest giver\"", "brief: holds a banned word");
  wrong("Every traveller who has crossed", "Every quest that has crossed", "knows[0]: holds a banned word");
  wrong("Word has come up the road", "A quest has come up the road", "knows_when[0].text: holds a banned word");
  wrong("home = \"the bridge and its gatehouse\"", "home = \"the quest bridge\"", "private.ground: holds a banned word");
}

TEST_CASE("PL6: a name in a character's file stands in its lexicon or the public one") {
  const auto speech_of = [](std::string_view from, std::string_view to) {
    return load_speech(pack_of(with_characters(kWarden, from, to)));
  };
  const auto wrong = [&](std::string_view from, std::string_view to, std::string_view words) {
    const auto speech = speech_of(from, to);
    REQUIRE_MESSAGE(!speech.has_value(), words);
    CHECK_MESSAGE(has_problem(speech.error(), words), words);
  };
  const std::string home = "home = \"the bridge and its gatehouse\"";
  wrong(home, "home = \"the Quill bridge\"",
        "private.ground: a capitalised word is in neither its lexicon nor the public one (PL6)");
  // A public word, a persona's name, or "I" and its contractions, needs no lexicon of its own.
  CHECK(speech_of(home, "home = \"the bridge I'm set to keep\"").has_value());
  CHECK(speech_of(home, "home = \"the bridge the Tarnished cross\"").has_value());
  CHECK(speech_of(home, "home = \"the bridge Roderika crossed\"").has_value());
}

TEST_CASE("PL3: a later truth reads what a character may, and hides at least what it reads (NPC §4.8)") {
  const std::string when = "when = \"knows('castle_fallen')\"";
  const auto refused = [&](std::string_view criterion, std::string_view words) {
    const auto k = Knowledge::build(pack_of(with_characters(kWarden, when, "when = \"" + std::string(criterion) + "\"")));
    REQUIRE_MESSAGE(!k.has_value(), criterion);
    CHECK_MESSAGE(has_problem(k.error(), words), describe(k.error().front()));
    CHECK(k.error().front().file == kWarden);  // the profile, by its own file
  };
  refused("world('castle_fallen')", "world()");  // what the world is at is no one's knowledge until the news comes
  refused("knows('no_such_stage')", "knows_when[0].when[0]: knows() names no world stage");
  refused("flag('test.no_such_flag')", "knows_when[0].when[0]: flag() names no alias of the catalogue");
  refused("knows('castle_fallen'", "knows_when[0]");
  // KN5: at a spoiler below the world stage it reads, a player who has not reached it could be shown the line.
  const auto k = Knowledge::build(pack_of(with_characters(kWarden, "spoiler = 1", "spoiler = 0")));
  REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
  std::vector<std::string> found;
  for (const UnitFinding& f : lint_units(*k, {}, {})) {
    if (f.rule == "KN5") found.push_back(describe(f));
  }
  REQUIRE(found.size() == 1);
  CHECK(found[0].find("KN5 error " + std::string(kWarden)) == 0);
  CHECK(found[0].find("knows_when[0].spoiler: lower than the flags and world stages its criteria read") != std::string::npos);
}

TEST_CASE("PL4: no two subjects of a profile share four words in a row") {
  const std::string file = fixture(kWarden);
  const std::size_t at = file.find("subjects = [");
  REQUIRE(at != std::string::npos);
  const std::string own = file.substr(at, file.find(']', at) + 1 - at);
  const auto speech_of = [&](std::string_view list) {
    return load_speech(pack_of(with_characters(kWarden, own, list)));
  };
  const auto twice = speech_of(
      "subjects = [\"the tolls of the old bridge\", \"who built the tolls of the old mill\", \"travellers\"]");
  REQUIRE_FALSE(twice.has_value());
  CHECK(has_problem(twice.error(), "subjects[1]: shares four words in a row with an earlier one (PL4)"));
  CHECK(speech_of("subjects = [\"tolls of the bridge\", \"tolls of the mill\", \"travellers\"]").has_value());
}

TEST_CASE("the player's layer over a character: its own file, merged as a persona's, and refused under the wrong kind") {
  const auto findings_of = [](std::string path, std::string text, ContentPack* out = nullptr) {
    std::vector<ContentFile> files = with_characters();
    files.push_back(ContentFile{std::move(path), std::move(text), ContentOrigin::Override});
    ContentPack pack = pack_of(files);
    const auto speech = load_speech(pack);
    REQUIRE(speech.has_value());
    std::vector<LayerFinding> found = pack.layer_findings;
    apply_layers(pack, *speech->prompt, speech->lint->lexicon(), found);
    if (out != nullptr) *out = std::move(pack);
    return found;
  };
  PersonaLayer layer;
  layer.persona = "test_glassblower";
  layer.of = LayerOf::Character;
  layer.file = layer_path(layer.persona, LayerOf::Character);
  layer.rev = 1;
  layer.fields["instructions"] = "Talks with her eyes on the furnace.";
  layer.fields["reply_words_max"] = 20;
  ContentPack pack;
  CHECK(findings_of("layers/character-test_glassblower.toml", layer_text(layer), &pack).empty());
  const Persona* g = pack.persona("test_glassblower");
  REQUIRE(g->layer.has_value());
  CHECK(g->reply_words_max == 20);
  CHECK(g->resolved(0).dump().find("Talks with her eyes on the furnace.") != std::string::npos);
  // One id names one profile: a persona's file over a character, and a character's over a persona, name none.
  const auto refused = [&](std::string id, LayerOf of) {
    PersonaLayer wrong = layer;
    wrong.persona = std::move(id);
    wrong.of = of;
    const auto found = findings_of(layer_path(wrong.persona, of), layer_text(wrong));
    return found.size() == 1 && found[0].problem == LayerProblem::Target && found[0].error;
  };
  CHECK(refused("test_glassblower", LayerOf::Persona));
  CHECK(refused("kale", LayerOf::Character));
}

TEST_CASE("the shipped cast counts the characters beside the personas, whatever the overrides hold") {
  std::vector<ContentFile> files = with_characters();
  const auto characters = [](const std::vector<PersonaRow>& rows) {
    return std::count_if(rows.begin(), rows.end(), [](const PersonaRow& r) { return r.character; });
  };
  // The test's own index is an override: the shipped one is counted.
  CHECK(characters(shipped_index(files)) == characters(load_content(builtin_content())->rows));
  std::erase_if(files, [](const ContentFile& f) {
    return f.origin == ContentOrigin::Shipped && f.path == "identity/characters.toml";
  });
  for (ContentFile& f : files) f.origin = ContentOrigin::Shipped;
  CHECK(characters(shipped_index(files)) == 2);
}
