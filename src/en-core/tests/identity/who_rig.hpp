#pragma once
// The identity tests' own helpers (who.hpp, cards.hpp, speech_table.hpp, npc_types.hpp, checks.hpp): the shipped
// content with overrides, the pack's lexicon, the identity built from a pack, and invented characters.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/core.hpp"
#include "en/core/who.hpp"
#include "../test_files.hpp"

namespace en::core::test {

inline ContentFile over(std::string path, std::string text) {
  return ContentFile{std::move(path), std::move(text), ContentOrigin::Override};
}

// The shipped content, with `extra` after it as the overrides folder's files.
inline std::vector<ContentFile> shipped_with(std::vector<ContentFile> extra = {}) {
  std::vector<ContentFile> files = builtin_content();
  for (ContentFile& f : extra) files.push_back(std::move(f));
  return files;
}

inline std::string shipped_text(std::string_view path) {
  for (const BuiltinFile& f : builtin_content_files()) {
    if (f.name == path) return std::string(f.text);
  }
  FAIL("no shipped file " << path);
  return {};
}

inline ContentPack pack_of(const std::vector<ContentFile>& files) {
  auto pack = load_content(files);
  REQUIRE(pack.has_value());
  return std::move(*pack);
}

inline Lexicon lexicon_of(const ContentPack& pack) {
  const auto text = [&](std::string_view path) {
    for (const ContentFile& f : pack.others) {
      if (f.path == path) return f.text;
    }
    return std::string();
  };
  auto lex = parse_lexicon(text("lexicon/banned.toml"), text("lexicon/safety.toml"));
  REQUIRE(lex.has_value());
  return std::move(*lex);
}

inline const std::vector<std::uint8_t>& hostile_teams() {
  static const std::vector<std::uint8_t> kTeams = world_facts().hostile_teams;
  return kTeams;
}

inline proto::Expected<Identity, std::vector<ContentError>> identity_of(const std::vector<ContentFile>& files,
                                                                        Realm realm = Realm::Game,
                                                                        std::vector<ContentError>* warnings = nullptr) {
  const ContentPack pack = pack_of(files);
  std::vector<ContentError> w;
  auto id = Identity::build(pack, lexicon_of(pack), realm, hostile_teams(), 1, warnings != nullptr ? *warnings : w);
  return id;
}

inline Identity loaded(const std::vector<ContentFile>& files, Realm realm = Realm::Game) {
  auto id = identity_of(files, realm);
  if (!id) {
    for (const ContentError& e : id.error()) MESSAGE(describe(e));
  }
  REQUIRE(id.has_value());
  return std::move(*id);
}

// Whether some error's words hold `part`.
inline bool has_problem(const std::vector<ContentError>& errors, std::string_view part) {
  return std::any_of(errors.begin(), errors.end(),
                     [&](const ContentError& e) { return describe(e).find(part) != std::string::npos; });
}

// The errors an identity build gives, or none when it builds.
inline std::vector<ContentError> problems_of(const std::vector<ContentFile>& files, Realm realm = Realm::Game) {
  auto id = identity_of(files, realm);
  return id ? std::vector<ContentError>{} : id.error();
}

// An invented character of the snapshot.
inline proto::Chr npc(std::uint64_t handle, std::uint32_t param, std::uint8_t team, std::uint32_t model = 0,
                      std::uint32_t entity = 0, std::uint8_t kind = 5) {
  proto::Chr c;
  c.handle = proto::ChrHandle{handle};
  c.param = param;
  c.team = team;
  c.model = model;
  c.entity = entity;
  c.kind = kind;
  return c;
}

inline constexpr std::uint8_t kHostile = 6;   // in teams.toml's hostile set
inline constexpr std::uint8_t kFriendly = 1;  // not

// A shipped file with one piece of text replaced (the test fails when the piece is not there).
inline std::string with_replaced(std::string text, std::string_view from, std::string_view to) {
  const std::size_t at = text.find(from);
  REQUIRE_MESSAGE(at != std::string::npos, "the text to replace is not there");
  text.replace(at, from.size(), to);
  return text;
}

// A shipped file with one whole line replaced: the first that starts with `key`.
inline std::string with_line(std::string text, std::string_view key, std::string_view line) {
  const std::size_t at = text.find("\n" + std::string(key));
  REQUIRE_MESSAGE(at != std::string::npos, "the line to replace is not there");
  const std::size_t end = text.find('\n', at + 1);
  text.replace(at + 1, end - at - 1, line);
  return text;
}

// The shipped castle soldiers' card, whatever the rounds in the game have made of its records: its whole range matched by
// a ci: record (so in the eval's realm alone), its scripted lines as told.
inline std::string castle_card(std::string_view scripted) {
  std::string card = with_line(shipped_text("archetypes/godrick_soldier.toml"), "match = ",
                               "match = { ranges = [[43110000, 43119999]], verified = true, "
                               "evidence = [\"ci: a fixture's range\"] }");
  return with_line(std::move(card), "scripted = ", "scripted = \"" + std::string(scripted) + "\"");
}

// The shipped content and the tests' overrides (the test persona on row 81100), with the castle soldiers' range
// verified by a ci: record (so in the eval's realm alone), and `more` after them.
inline std::vector<ContentFile> verified_godrick(std::vector<ContentFile> more = {}) {
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(over("archetypes/godrick_soldier.toml", castle_card("unknown")));
  for (ContentFile& f : more) files.push_back(std::move(f));
  return files;
}

}  // namespace en::core::test
