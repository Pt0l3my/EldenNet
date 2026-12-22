// The overrides folder read again while the game runs (content_again.hpp; ARCH §11.6): a file of the player's own that
// is refused now stays at the version that loaded last, any other refuses the load, and the Content packs page says
// which it was. Every text is invented.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/core/content_again.hpp"
#include "en/core/content_view.hpp"
#include "en/core/core.hpp"

using namespace en::core;
namespace pr = en::proto;

namespace {

constexpr const char* kLayer = "layers/persona-kale.toml";

std::vector<ContentFile> with(std::vector<ContentFile> extra) {
  std::vector<ContentFile> files = builtin_content();
  for (ContentFile& f : extra) files.push_back(std::move(f));
  return files;
}
ContentFile over(std::string path, std::string text) {
  return ContentFile{std::move(path), std::move(text), ContentOrigin::Override};
}
ContentFile notes(std::string instructions) {
  return over(kLayer, "schema = 1\ntarget = \"persona:kale\"\nrev = 1\ninstructions = \"" + instructions + "\"\n");
}
const std::string kBad = "schema = 1\ntarget = \"persona:kale\"\nrev = 2\nreply_words_max = 5\n";  // out of range

// What a character's notes are in the parts made; empty for none.
std::string notes_in(const ContentAgain& a) {
  const Persona* p = a.parts ? a.parts->pack.persona("kale") : nullptr;
  if (p == nullptr || !p->layer) return {};
  const auto it = p->layer->fields.find("instructions");
  return it != p->layer->fields.end() ? it->get<std::string>() : std::string();
}

const pr::OverrideFile* row(const pr::ContentView& v, std::string_view path) {
  for (const pr::OverrideFile& f : v.overrides) {
    if (f.path == path) return &f;
  }
  return nullptr;
}

}  // namespace

TEST_CASE("again: a slip in a file of the player's keeps the version before; mended, the new one is taken") {
  LastLoaded last(with({}));
  ContentAgain a = last.make(with({notes("Hums an old road song.")}), Realm::Game);
  REQUIRE(a.parts);
  CHECK(a.held.empty());
  CHECK(notes_in(a) == "Hums an old road song.");

  // Refused as it stands now: the version before is in the parts, and what is wrong is told of the file as it is.
  for (int slip = 0; slip < 2; ++slip) {
    a = last.make(with({over(kLayer, slip == 0 ? kBad : "schema = 1\ntarget = ")}), Realm::Game);
    REQUIRE(a.parts);
    REQUIRE_FALSE(a.held.empty());
    CHECK(a.held[0].file == kLayer);
    CHECK(a.held[0].error);
    CHECK(notes_in(a) == "Hums an old road song.");
    for (const LayerFinding& f : a.parts->layer_findings) CHECK_FALSE(f.error);  // its own warnings alone
  }
  a = last.make(with({notes("Counts his coins twice.")}), Realm::Game);
  REQUIRE(a.parts);
  CHECK(a.held.empty());
  CHECK(notes_in(a) == "Counts his coins twice.");

  // Deleted: nothing of it is kept, and a refused one put in its place is refused alone.
  a = last.make(with({}), Realm::Game);
  REQUIRE(a.parts);
  CHECK(notes_in(a).empty());
  a = last.make(with({over(kLayer, kBad)}), Realm::Game);
  REQUIRE(a.parts);
  CHECK(a.held.empty());
  CHECK(notes_in(a).empty());
  CHECK_FALSE(a.parts->layer_findings.empty());
}

TEST_CASE("again: a file already refused at the start is no version to go back to") {
  LastLoaded last(with({over(kLayer, kBad)}));
  const ContentAgain a = last.make(with({over(kLayer, "schema = 1\ntarget = ")}), Realm::Game);
  REQUIRE(a.parts);
  CHECK(a.held.empty());
  REQUIRE_FALSE(a.parts->layer_findings.empty());
  CHECK(a.parts->layer_findings[0].file == kLayer);
}

TEST_CASE("again: any other file refuses the load, and the player's versions wait for one that passes") {
  LastLoaded last(with({notes("Hums an old road song.")}));
  const ContentFile broken = over("personas/kale.toml", "schema = 1\nid = \"kale\"\nan_unknown_key = 3\n");
  ContentAgain a = last.make(with({notes("Counts his coins twice."), broken}), Realm::Game);
  REQUIRE_FALSE(a.parts);
  CHECK_FALSE(a.parts.error().empty());
  CHECK(a.held.empty());
  a = last.make(with({over(kLayer, kBad), broken}), Realm::Game);
  CHECK_FALSE(a.parts);
  // The broken one gone: the version that loaded last is still the first, since the second never did.
  a = last.make(with({over(kLayer, kBad)}), Realm::Game);
  REQUIRE(a.parts);
  CHECK_FALSE(a.held.empty());
  CHECK(notes_in(a) == "Hums an old road song.");
}

TEST_CASE("again: Content packs says a file is refused and what stays in use") {
  Core core;
  pr::ContentView v;
  const std::vector<ContentFile> first = with({notes("Hums an old road song.")});
  REQUIRE(core.load_content(first, Realm::Game).empty());
  record_load(v, first, {}, core, Realm::Game, 1'000, pr::ReloadLayer::All);
  LastLoaded last(first);
  ContentAgain a = last.make(with({over(kLayer, kBad), over("disable.toml", "personas = [\"gostoc\"]\n")}), Realm::Game);
  REQUIRE(a.parts);
  core.take_content(std::move(*a.parts));
  record_load(v, a.files, {}, core, Realm::Game, 2'000, pr::ReloadLayer::Overrides, a.held);
  REQUIRE(row(v, kLayer) != nullptr);
  CHECK(row(v, kLayer)->state == pr::OverrideState::Kept);
  REQUIRE_FALSE(row(v, kLayer)->problems.empty());
  CHECK(row(v, kLayer)->problems[0].words.find("reply_words_max: refused: ") == 0);
  CHECK(row(v, "disable.toml")->state == pr::OverrideState::Loaded);
  CHECK(v.off_personas == std::vector<std::string>{"gostoc"});
  REQUIRE(v.reloads.size() == 2);
  CHECK(v.reloads[0].ok);
  CHECK(v.reloads[0].warnings == core.content_warnings().size() + a.held.size());
}

TEST_CASE("again: the same overrides, whatever order the folder gives them in") {
  const ContentFile one = over("disable.toml", "personas = []\n");
  const ContentFile two = notes("Hums an old road song.");
  CHECK(same_overrides(with({one, two}), with({two, one})));
  CHECK(same_overrides(with({one}), std::vector<ContentFile>{one}));  // the shipped files are not looked at
  CHECK_FALSE(same_overrides(with({one, two}), with({one})));
  CHECK_FALSE(same_overrides(with({two}), with({notes("Counts his coins twice.")})));
}
