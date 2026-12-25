// The content pack's speech (speech_content.hpp; WHY§364, WHY§388): the shipped prompts and lexicon load with the pack,
// a pack whose prompts or lexicon fail is refused by the core with the old content kept, and block 2's content lint:
// an error for shipped content and a test persona, a warning for the player's own record, which still renders. Every
// persona and line here is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/content_parts.hpp"
#include "en/core/speech_content.hpp"
#include "../test_files.hpp"

using namespace en::core;
using namespace en::core::test;

namespace {

// An invented persona whose block 2 is far past its 130 tokens: its identity, role, summary and appearance near their
// schema caps (40, 20, 60 and 40 words).
constexpr const char* kWordy = R"toml(id = "heron"
schema = 1
drafted = "hand"
review = "ci"
display_name_fallback = "Heron"
register = "formal"
pronouns = "he"
deflections = ["Not today.", "Ask the wind.", "That is mine to keep."]
[public]
summary = "A tall and patient wader of the shallows who has fished the same bend of the slow brown river for more seasons than the oldest of the reed-cutters can remember, and who speaks to anyone who stands still long enough beside the water to hear him out, of the fish and the weather and the way the bank has moved."
appearance = "A long-legged old man in a grey coat patched at both elbows, his beard thin and white, a crooked wooden staff in one hand and a basket of woven willow on his back, his boots always wet to the knee."
role = "the old fisher of the river bend, who knows every eddy and every shallow from the weir to the ford"
[[stages]]
id = "base"
when = "true"
identity = "You are Heron, the old fisher of the slow river's bend, who has watched the water rise and fall for longer than anyone living, and who keeps count of every flood and every drought in notches on a post."
road = "You fish the river's bend."
at = "limgrave"
state = "awake"
)toml";

constexpr const char* kHeronRow = R"toml(
[[persona]]
id = "heron"
file = "personas/heron.toml"
npc_params = [ { param = 4200, form = "default", verified = true } ]
)toml";

// The shipped pack with an index that adds the heron, from `origin`, test_only or not.
std::vector<ContentFile> with_heron(ContentOrigin origin, bool test_only) {
  std::vector<ContentFile> files = builtin_content();
  std::string index = "schema = 1\n";
  index += kHeronRow;
  if (test_only) index += "test_only = true\n";
  files.push_back(ContentFile{"identity/personas.toml", index, ContentOrigin::Override});
  files.push_back(ContentFile{"personas/heron.toml", kWordy, origin});
  return files;
}

bool mentions(const std::vector<ContentError>& errors, const std::string& file, const std::string& words) {
  return std::any_of(errors.begin(), errors.end(), [&](const ContentError& e) {
    return e.file == file && e.problem.find(words) != std::string::npos;
  });
}

}  // namespace

TEST_CASE("the shipped pack's prompts and lexicon load with it, with no warning") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto speech = load_speech(*pack);
  REQUIRE_MESSAGE(speech.has_value(), (speech.has_value() ? std::string() : describe(speech.error().front())));
  REQUIRE(speech->prompt != nullptr);
  REQUIRE(speech->lint != nullptr);
  CHECK(speech->warnings.empty());
  CHECK_FALSE(speech->lint->lexicon().banned.empty());
  CHECK(speech->lint->lexicon().safety_always.empty());  // shipped with no entries: the owner's step (O107)
  // The shipped test persona's block 2 is within its cap at every stage.
  const Persona& keeper = *pack->persona("lantern_keeper");
  for (std::size_t i = 0; i < keeper.stages.size(); ++i) {
    const nlohmann::json record = keeper.resolved(i);
    DialogueContext c;
    c.persona = keeper.id;
    c.record = &record;
    c.name = keeper.display_name_fallback;
    const auto t = speech->prompt->block_tokens(c, Block::Identity);
    REQUIRE(t);
    CHECK(*t <= kBlocks[static_cast<std::size_t>(Block::Identity)].cap);
  }
}

TEST_CASE("every shipped persona's prompt opens with its name, at every stage (O254)") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto speech = load_speech(*pack);
  REQUIRE(speech.has_value());
  std::size_t described = 0;
  for (const Persona& p : pack->personas) {
    for (std::size_t i = 0; i < p.stages.size(); ++i) {
      CAPTURE(p.id);
      CAPTURE(p.stages[i].id);
      const nlohmann::json record = p.resolved(i);
      DialogueContext c;
      c.persona = p.id;
      c.record = &record;
      c.name = p.name_at(i);
      auto r = speech->prompt->render(c);
      REQUIRE(r.has_value());
      REQUIRE_FALSE(r->messages.empty());
      const std::string text = r->messages[0].joined();
      // "You are ", then the name shown with it, whole or less the title that a clause of its own names.
      const std::string name(p.name_at(i));
      REQUIRE(text.rfind("You are ", 0) == 0);
      const std::string head = text.substr(8, text.find('.') - 8);
      CAPTURE(head);
      CHECK(name.rfind(head, 0) == 0);
      const auto stage = record.find("stage");
      if (stage != record.end() && stage->contains("identity") && stage->at("identity").is_string()) {
        described += stage->at("identity").get_ref<const std::string&>().starts_with("You are ") ? 0 : 1;
      }
      // The name put before it leaves the block within its cap.
      const auto t = speech->prompt->block_tokens(c, Block::Identity);
      REQUIRE(t);
      CHECK(*t <= kBlocks[static_cast<std::size_t>(Block::Identity)].cap);
    }
  }
  CHECK(described > 0);
}

TEST_CASE("a pack whose prompts or lexicon fail is refused, and the core keeps its old content") {
  Core core;
  REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
  REQUIRE(core.directory().size() == 1);
  const std::uint64_t hash = core.directory().pack().hash;

  const auto refused = [&](std::vector<ContentFile> files) {
    const std::vector<ContentError> errors = core.load_content(files, Realm::Eval);
    CHECK(core.directory().pack().hash == hash);  // the old content stays
    return errors;
  };
  // A block's part missing.
  std::vector<ContentFile> files = content_with_overrides();
  files.erase(std::remove_if(files.begin(), files.end(),
                             [](const ContentFile& f) { return f.path.rfind("prompts/dialogue/11_", 0) == 0; }),
              files.end());
  std::vector<ContentError> e = refused(files);
  REQUIRE(e.size() == 1);
  CHECK(e[0].file == "prompts/");
  CHECK(e[0].problem.find("no part 11") != std::string::npos);
  // A template naming what the data does not hold, in the player's overrides.
  files = content_with_overrides();
  files.push_back(ContentFile{"prompts/dialogue/09_scene.j2", "[ user ]\n{{ scene.secret_weather }}", ContentOrigin::Override});
  e = refused(files);
  REQUIRE(e.size() == 1);
  CHECK(e[0].file == "prompts/");
  // The lexicon missing, or malformed.
  files = content_with_overrides();
  files.erase(std::remove_if(files.begin(), files.end(), [](const ContentFile& f) { return f.path == kSafetyPath; }),
              files.end());
  e = refused(files);
  REQUIRE(e.size() == 1);
  CHECK(e[0].file == "lexicon/safety.toml");
  CHECK(e[0].problem == "is missing");
  files = content_with_overrides();
  files.push_back(ContentFile{std::string(kBannedPath), "format = 2\n", ContentOrigin::Override});
  e = refused(files);
  REQUIRE(e.size() == 1);
  CHECK(e[0].file == "lexicon/banned.toml");
  // The light check's keys missing or malformed (O224).
  files = content_with_overrides();
  files.erase(std::remove_if(files.begin(), files.end(), [](const ContentFile& f) { return f.path == kLightPath; }),
              files.end());
  e = refused(files);
  REQUIRE(e.size() == 1);
  CHECK(e[0].file == "lexicon/lightcheck.toml");
  CHECK(e[0].problem == "is missing");
  files = content_with_overrides();
  files.push_back(ContentFile{std::string(kLightPath), "format = 2\n", ContentOrigin::Override});
  e = refused(files);
  REQUIRE(e.size() == 1);
  CHECK(e[0].problem == "format must be 1");
  // And a good pack loads again.
  CHECK(core.load_content(content_with_overrides(), Realm::Eval).empty());
}

TEST_CASE("block 2's content lint: an error for shipped content and a test persona, a warning for the player's own") {
  // Shipped: refused.
  auto pack = load_content(with_heron(ContentOrigin::Shipped, false));
  REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : describe(pack.error().front())));
  auto speech = load_speech(*pack);
  REQUIRE_FALSE(speech.has_value());
  REQUIRE(speech.error().size() == 1);
  CHECK(speech.error()[0].file == "personas/heron.toml");
  CHECK(speech.error()[0].line > 0);
  CHECK(mentions(speech.error(), "personas/heron.toml", "stages[0]: block 2"));
  CHECK(mentions(speech.error(), "personas/heron.toml", "past its cap of 130"));
  CHECK(speech.error()[0].problem.find("fisher") == std::string::npos);  // never a value of the file

  // A test persona in the player's overrides folder: refused too.
  pack = load_content(with_heron(ContentOrigin::Override, true));
  REQUIRE(pack.has_value());
  CHECK_FALSE(load_speech(*pack).has_value());

  // The player's own record: a warning, and the pack loads; the persona still renders, under the hard cap.
  Core core;
  CHECK(core.load_content(with_heron(ContentOrigin::Override, false), Realm::Game).empty());
  // One warning of the record; speech.toml's own are of the characters whom the one-row index above leaves out.
  CHECK(std::count_if(core.content_warnings().begin(), core.content_warnings().end(),
                      [](const ContentError& e) { return e.file != "identity/speech.toml"; }) == 1);
  CHECK(mentions(core.content_warnings(), "personas/heron.toml", "past its cap of 130"));
  REQUIRE(core.directory().find("heron").has_value());
  pack = load_content(with_heron(ContentOrigin::Override, false));
  REQUIRE(pack.has_value());
  speech = load_speech(*pack);
  REQUIRE(speech.has_value());
  REQUIRE(speech->warnings.size() == 1);
  const nlohmann::json record = pack->persona("heron")->resolved(0);
  DialogueContext c;
  c.persona = "heron";
  c.record = &record;
  c.name = "Heron";
  const auto r = speech->prompt->report(c);
  REQUIRE(r);
  CHECK(r->blocks[static_cast<std::size_t>(Block::Identity)].over_cap);
  CHECK(r->prompt.tokens <= kPromptHardCap);
  // A later load without it clears the warning.
  CHECK(core.load_content(builtin_content(), Realm::Game).empty());
  CHECK(core.content_warnings().empty());
}

TEST_CASE("O193: block 2 says what it is, in the summary's place; block 3 whom it serves; each only when set") {
  // An invented persona with both fields, short enough for block 2's cap.
  std::string reed = kWordy;
  const auto cut = [&](const std::string& from, const std::string& to) {
    const auto at = reed.find(from);
    REQUIRE(at != std::string::npos);
    const auto end = reed.find('\n', at);
    reed.replace(at, end - at, to);
  };
  cut("summary = ", "summary = \"A patient fisher of the river bend.\"");
  cut("appearance = ", "appearance = \"A grey coat, wet boots.\"");
  cut("role = ", "role = \"the old fisher\"\nwhat_they_are = \"A fisher of the slow river, older than the weir.\"\n"
                 "[private]\nallegiance = \"the river and the reed-cutters who share it.\"");
  cut("identity = ", "identity = \"You are Heron.\"");
  std::vector<ContentFile> files = builtin_content();
  files.push_back(
      ContentFile{"identity/personas.toml", std::string("schema = 1\n") + kHeronRow, ContentOrigin::Override});
  files.push_back(ContentFile{"personas/heron.toml", reed, ContentOrigin::Shipped});
  auto pack = load_content(files);
  REQUIRE_MESSAGE(pack.has_value(), (pack.has_value() ? std::string() : describe(pack.error().front())));
  auto speech = load_speech(*pack);
  REQUIRE_MESSAGE(speech.has_value(), (speech.has_value() ? std::string() : describe(speech.error().front())));
  const auto text_of = [&](const nlohmann::json& record) {
    DialogueContext c;
    c.persona = "heron";
    c.record = &record;
    c.name = "Heron";
    const auto r = speech->prompt->report(c);
    REQUIRE(r);
    CHECK_FALSE(r->blocks[static_cast<std::size_t>(Block::Identity)].over_cap);
    std::string out;
    for (const auto& m : r->prompt.messages) out += m.joined() + "\n";
    return out;
  };
  nlohmann::json record = pack->persona("heron")->resolved(0);
  std::string text = text_of(record);
  // The fields are phrases: a final full stop goes, and the clause ends with its own.
  CHECK(text.find("What you are: A fisher of the slow river, older than the weir.") != std::string::npos);
  CHECK(text.find("Whom you serve: the river and the reed-cutters who share it.") != std::string::npos);
  CHECK(text.find("it..") == std::string::npos);
  // What it is stands in for the summary in block 2 (WHY§963): the stage's road and place say the rest.
  CHECK(text.find("A patient fisher of the river bend.") == std::string::npos);
  // Unset: neither clause, nor any word of them, and the summary is back.
  record["public"].erase("what_they_are");
  record["private"].erase("allegiance");
  text = text_of(record);
  CHECK(text.find("What you are:") == std::string::npos);
  CHECK(text.find("Whom you serve:") == std::string::npos);
  // A child's profile keeps courting out of its talk, by a line of block 3; no one else's says a word of it.
  CHECK(text.find("You are a child.") == std::string::npos);
  record["young"] = true;
  CHECK(text_of(record).find("You are a child. Courting, kissing and the like are not for you: you never take up such "
                             "talk, whoever starts it") != std::string::npos);
  CHECK(text.find("A patient fisher of the river bend.") != std::string::npos);
}

TEST_CASE("one load names every error: a prompt's cap and a seed's rule together, not the first kind alone") {
  std::vector<ContentFile> files = builtin_content();
  const auto change = [&files](std::string_view path, std::string_view from, const std::string& to) {
    const auto f = std::find_if(files.begin(), files.end(), [&](const ContentFile& x) { return x.path == path; });
    REQUIRE(f != files.end());
    const std::size_t at = f->text.find(from);
    REQUIRE(at != std::string::npos);
    f->text.replace(at, from.size(), to);
  };
  std::string words;  // few words and many tokens: within the field's own limit, past block 2's
  for (int i = 0; i < 13; ++i) words += "immeasurably-immeasurably-immeasurably ";
  change("personas/bernahl.toml", "appearance = \"", "appearance = \"" + words);
  change("archetypes/demi_human.toml", "\"Shiny one! Get it!\"", "\"One. Two. Three. Four. Five.\"");
  const auto parts = make_content(files, Realm::Game);
  REQUIRE_FALSE(parts.has_value());
  const auto names = [&](std::string_view file, std::string_view problem) {
    return std::any_of(parts.error().begin(), parts.error().end(), [&](const ContentError& e) {
      const std::string s = describe(e);
      return s.find(file) != std::string::npos && s.find(problem) != std::string::npos;
    });
  };
  CHECK(names("personas/bernahl.toml", "block 2"));
  CHECK(names("archetypes/demi_human.toml", "seed rule 6"));
}

TEST_CASE("the shipped child says so in its own prompt, and of the others only the young one on her ruin does") {
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  const Persona* bairn = pack->persona("jar_bairn");
  REQUIRE(bairn != nullptr);
  CHECK(bairn->resolved(0).value("young", false));
  for (const Persona& p : pack->personas) {
    CAPTURE(p.id);
    CHECK(p.resolved(0).value("young", false) == (p.id == "jar_bairn" || p.id == "aureliette"));
  }
}

TEST_CASE("the shipped light check's keys: every persona a row of the shipped index, each with a key (O224)") {
  const std::vector<ContentFile> files = builtin_content();
  const auto light = std::find_if(files.begin(), files.end(), [](const ContentFile& f) { return f.path == kLightPath; });
  REQUIRE(light != files.end());
  const auto list = parse_light(light->text);
  REQUIRE(list.has_value());
  CHECK(list->personas.size() >= 40);
  const auto index = std::find_if(files.begin(), files.end(),
                                  [](const ContentFile& f) { return f.path == "identity/personas.toml"; });
  REQUIRE(index != files.end());
  for (const auto& [id, keys] : list->personas) {
    CAPTURE(id);
    CHECK(index->text.find("id = \"" + id + "\"") != std::string::npos);
    CHECK_FALSE(keys.empty());
  }
}
