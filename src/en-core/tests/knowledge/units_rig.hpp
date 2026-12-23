#pragma once
// The knowledge fixtures' world (tests/fixtures/knowledge/; proposal 0006): the shipped content, without the encyclopedia
// laid over the shipped library alone (test_book.cpp has one of its own), and the pilot's
// overrides, the CI fixture persona test_stake bound beside him, the invented library and the two NPCs' files, and the
// toll-warden named as a character. Invented data throughout.
#include <doctest.h>

#include <string>
#include <vector>

#include "../test_files.hpp"
#include "en/core/core.hpp"
#include "en/core/knowledge.hpp"

namespace en::core::test {

inline constexpr std::string_view kKnowledgeFixtures = "tests/fixtures/knowledge/";

inline std::vector<ContentFile> units_files() {
  std::vector<ContentFile> files = builtin_content();
  std::erase_if(files, [](const ContentFile& f) { return f.path.rfind(kBookDir, 0) == 0; });
  for (ContentFile& f : files_under("tests/scenarios/talk/pilot-overrides/", ContentOrigin::Override)) {
    if (f.path == "identity/personas.toml") {
      f.text +=
          "\n[[persona]]\nid = \"test_stake\"\nfile = \"personas/test_stake.toml\"\n"
          "npc_params = [ { param = 81900, form = \"default\", expect_name_id = 0, verified = true } ]\n"
          "test_only = true\n";
    }
    files.push_back(std::move(f));
  }
  files.push_back(ContentFile{"personas/test_stake.toml", std::string(test_file("tests/fixtures/personas/test_stake.toml")),
                              ContentOrigin::Override});
  for (ContentFile& f : files_under(kKnowledgeFixtures, ContentOrigin::Shipped)) {
    if (f.path.rfind("knowledge/", 0) == 0) files.push_back(std::move(f));
  }
  return files;
}

// The shipped gates of knowledge/floors.toml (O207), from their heading to the file's end. A test that sets gates of
// its own replaces this block, so its rows are the only gates and are numbered from gate[0].
inline std::string shipped_gates() {
  std::string text;
  for (const BuiltinFile& f : builtin_content_files()) {
    if (f.name == kFloorsFile) text = std::string(f.text);
  }
  const std::size_t at = text.find("\n# The gates of the 21 regions");
  REQUIRE(at != std::string::npos);
  return text.substr(at);
}

inline std::vector<KnowledgeSubject> units_characters() {
  return {KnowledgeSubject{"test_tollwarden", "limgrave", {"limgrave"}}};
}

struct UnitsWorld {
  ContentPack pack;
  Knowledge knowledge;
};

inline UnitsWorld units_world() {
  const std::vector<ContentFile> files = units_files();
  auto pack = load_content(files);
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : describe(pack.error().front())));
  const std::vector<KnowledgeSubject> characters = units_characters();
  auto k = Knowledge::build(*pack, characters);
  REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
  return UnitsWorld{std::move(*pack), std::move(*k)};
}

// The fixtures' world once `change` has had its files.
template <typename Change>
UnitsWorld units_world_with(Change&& change) {
  std::vector<ContentFile> files = units_files();
  change(files);
  auto pack = load_content(files);
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : describe(pack.error().front())));
  const std::vector<KnowledgeSubject> characters = units_characters();
  auto k = Knowledge::build(*pack, characters);
  REQUIRE_MESSAGE(k.has_value(), (k ? std::string() : describe(k.error().front())));
  return UnitsWorld{std::move(*pack), std::move(*k)};
}

// A fixture flag state by name (tests/fixtures/flagstates/): every alias verified.
inline FlagState units_state(const UnitsWorld& w, const std::string& name) {
  auto fs = w.knowledge.fixture(test_file("tests/fixtures/flagstates/" + name + ".toml"));
  REQUIRE_MESSAGE(fs.has_value(), name);
  return *fs;
}

// The same state with one alias left unverified: it reads Unknown whatever its bit says (MEM §6.4).
inline FlagState unverified(const UnitsWorld& w, FlagState fs, std::string_view alias) {
  const auto i = w.knowledge.catalogue().find(alias);
  REQUIRE_MESSAGE(i.has_value(), alias);
  fs.verified[*i] = 0;
  return fs;
}

inline std::size_t units_subject(const UnitsWorld& w, std::string_view id) {
  const auto s = w.knowledge.subject(id);
  REQUIRE_MESSAGE(s.has_value(), id);
  return *s;
}

// What Knowledge::build says of the fixtures' files once `change` has had them, as text.
template <typename Change>
std::vector<std::string> units_errors(Change&& change, bool with_characters = true) {
  std::vector<ContentFile> files = units_files();
  change(files);
  auto pack = load_content(files);
  REQUIRE_MESSAGE(pack.has_value(), (pack ? std::string() : describe(pack.error().front())));
  const std::vector<KnowledgeSubject> characters = with_characters ? units_characters() : std::vector<KnowledgeSubject>{};
  auto k = Knowledge::build(*pack, characters);
  std::vector<std::string> out;
  if (!k) {
    for (const ContentError& e : k.error()) out.push_back(describe(e));
  }
  return out;
}

// One file's text changed: the first `from` replaced by `to`.
inline std::vector<std::string> units_errors_with(const std::string& path, const std::string& from, const std::string& to) {
  return units_errors([&](std::vector<ContentFile>& files) {
    bool changed = false;
    for (ContentFile& f : files) {
      if (f.path != path) continue;
      const auto at = f.text.find(from);
      REQUIRE_MESSAGE(at != std::string::npos, from);
      f.text.replace(at, from.size(), to);
      changed = true;
    }
    REQUIRE_MESSAGE(changed, path);
  });
}

// One more file, as shipped content.
inline std::vector<std::string> units_errors_adding(const std::string& path, const std::string& text) {
  return units_errors([&](std::vector<ContentFile>& files) { files.push_back(ContentFile{path, text, ContentOrigin::Shipped}); });
}

inline bool any_has(const std::vector<std::string>& errors, std::string_view words) {
  for (const std::string& e : errors) {
    if (e.find(words) != std::string::npos) return true;
  }
  return false;
}

inline std::string joined(const std::vector<std::string>& errors) {
  std::string out;
  for (const std::string& e : errors) out += e + "\n";
  return out;
}

}  // namespace en::core::test
