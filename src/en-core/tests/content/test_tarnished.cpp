// The Tarnished's own bio (profile.hpp; NPC §4.7; O46): its file read, written and read back, what refuses it, and the
// words of block 8 it makes. Every text is invented.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../test_files.hpp"
#include "en/core/memory.hpp"
#include "en/core/profile.hpp"
#include "en/core/speech_content.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

ContentFile bio(std::string t) {
  return ContentFile{std::string(kTarnishedPath), std::move(t), ContentOrigin::Override};
}

std::vector<LayerFinding> read(const std::string& t, std::optional<PersonaLayer>* out = nullptr) {
  std::vector<LayerFinding> found;
  auto l = read_layer(bio(t), found);
  CHECK(l.has_value() == std::none_of(found.begin(), found.end(), [](const LayerFinding& f) { return f.error; }));
  if (out != nullptr) *out = std::move(l);
  return found;
}

bool only(const std::vector<LayerFinding>& fs, std::string_view field, LayerProblem p) {
  return fs.size() == 1 && fs[0].field == field && fs[0].problem == p && fs[0].error;
}

std::vector<ContentFile> with(std::string t) {
  std::vector<ContentFile> files = builtin_content();
  files.push_back(bio(std::move(t)));
  return files;
}

// The words every character reads of the Tarnished, as the core loads them.
std::string seen_of(const std::vector<ContentFile>& files, std::vector<LayerFinding>* out = nullptr) {
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  auto speech = load_speech(*pack);
  REQUIRE(speech.has_value());
  std::vector<LayerFinding> found = pack->layer_findings;
  apply_layers(*pack, *speech->prompt, speech->lint->lexicon(), found);
  if (out != nullptr) *out = found;
  return pack->tarnished_seen;
}

}  // namespace

TEST_CASE("the Tarnished's bio: one file of its own at the overrides' top") {
  CHECK(layer_path(kTarnishedId, LayerOf::Tarnished) == kTarnishedPath);
  CHECK(layer_target(kTarnishedPath) == LayerTarget{std::string(kTarnishedId), LayerOf::Tarnished});
  CHECK_FALSE(layer_target("layers/tarnished.toml"));
  CHECK_FALSE(layer_target("layers/tarnished-tarnished.toml"));
  CHECK_FALSE(layer_target("characters/tarnished.toml"));
}

TEST_CASE("the Tarnished's bio: it reads whole, and its text reads back as it was") {
  std::optional<PersonaLayer> l;
  REQUIRE(read("schema = 1\nrev = 2\n[public]\nsummary = \"A wanderer.\"\nappearance = \"Tall.\"\n", &l).empty());
  REQUIRE(l.has_value());
  CHECK(l->of == LayerOf::Tarnished);
  CHECK(l->persona == kTarnishedId);
  CHECK(l->rev == 2);
  CHECK(l->fields.size() == kTarnishedFields.size());
  l->assisted = true;
  l->fields["appearance"] = "Tall, in a \"borrowed\" cloak.";
  std::optional<PersonaLayer> back;
  REQUIRE(read(layer_text(*l), &back).empty());
  CHECK(back == l);
  l->fields.clear();  // nothing written: still a file
  REQUIRE(read(layer_text(*l), &back).empty());
  CHECK(back == l);
}

TEST_CASE("the Tarnished's bio: what refuses the file") {
  const std::string head = "schema = 1\nrev = 1\n";
  std::string long_text;
  for (int i = 0; i < 41; ++i) long_text += "word ";
  CHECK(only(read(head + "[public]\nappearance = \"" + long_text + "\"\n"), "appearance", LayerProblem::TooManyWords));
  CHECK(read(head + "[public]\nsummary = \"" + long_text + "\"\n").empty());  // sixty for who they appear to be
  CHECK(only(read(head + "[public]\nsummary = 4\n"), "summary", LayerProblem::WrongType));
  CHECK(only(read(head + "summary = \"Tall.\"\n"), "", LayerProblem::UnknownKey));  // out of its table
  CHECK(only(read(head + "[public]\nrole = \"a king\"\n"), "", LayerProblem::UnknownKey));
  CHECK(only(read(head + "[private]\nseeks = \"a throne\"\n"), "", LayerProblem::UnknownKey));
  CHECK(only(read("schema = 9\nfuture = true\n"), "", LayerProblem::NewerSchema));
  CHECK(only(read("schema = 1\nrev = \"x\"\n"), "", LayerProblem::WrongType));
}

TEST_CASE("the Tarnished's bio: both fields become one paragraph, and an error leaves it out alone") {
  const std::string head = "schema = 1\nrev = 1\n[public]\n";
  CHECK(seen_of(builtin_content()).empty());
  CHECK(seen_of(with(head + "summary = \"A wanderer who pays in full\"\nappearance = \"Tall, in grey.  \"\n")) ==
        "A wanderer who pays in full. Tall, in grey.");
  CHECK(seen_of(with(head + "appearance = \"Tall!\"\n")) == "Tall!");
  CHECK(seen_of(with(head + "appearance = \"   \"\n")).empty());
  std::vector<LayerFinding> found;
  CHECK(seen_of(with(head + "summary = \"A {{ name }}.\"\nappearance = \"Tall.\"\n"), &found).empty());
  CHECK(only(found, "summary", LayerProblem::Template));
  // Only the overrides folder may hold one: nobody is shipped a look.
  auto files = builtin_content();
  files.push_back(ContentFile{std::string(kTarnishedPath), head, ContentOrigin::Shipped});
  CHECK_FALSE(load_content(files).has_value());
  // The editor's check runs the same load, and names the file's findings alone.
  const LayerCheck c = check_layer(builtin_content(), bio(head + "summary = \"Tall.\"\n"));
  CHECK(c.ok());
  CHECK(c.layer.has_value());
  CHECK_FALSE(check_layer(builtin_content(), bio(head + "summary = \"A {{ name }}.\"\n")).layer.has_value());
}

TEST_CASE("the Tarnished's bio: its draft is of its own two fields") {
  CHECK(draft_schema(LayerOf::Tarnished)["properties"].size() == 2);
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  auto speech = load_speech(*pack);
  REQUIRE(speech.has_value());
  DraftInput in;
  in.of = LayerOf::Tarnished;
  in.kind_phrase = "the writer's own character, as a stranger sees them";
  in.notes = "tall, quiet, pays what they owe";
  const auto m = draft_messages(pack->others, in);
  REQUIRE(m);
  std::string text;
  for (const proto::Message& x : *m) text += x.joined() + "\n";
  CHECK(text.find("Kind: the writer's own character, as a stranger sees them.") != std::string::npos);
  CHECK(text.find("appearance: how they look and what they wear, at most 40 words") != std::string::npos);
  const DraftResult r = read_draft(
      "{\"summary\": \"A quiet stranger. Sworn to Saint Morwen.\", \"appearance\": \"Tall.\", \"identity\": \"You.\"}", in,
      speech->lint->lexicon());
  CHECK(r.draft == nlohmann::json{{"summary", "A quiet stranger."}, {"appearance", "Tall."}});
  CHECK(r.dropped == 1);
}
