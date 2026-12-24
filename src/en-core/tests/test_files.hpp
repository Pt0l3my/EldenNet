#pragma once
// The tests' own files, built in at configure time (en-core's CMakeLists.txt): the overrides folder that binds the
// test persona (tests/scenarios/talk/overrides/), the fixture flag states and the truth tables, each by its path from
// the repository's root. Built in so that the Windows builds read no path under Wine.
#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "en/core/content.hpp"
#include "en/core/core.hpp"

namespace en::core::test {

[[nodiscard]] std::span<const BuiltinFile> test_files() noexcept;

// The files below `prefix` (a folder of the repository, ending in '/'), with the prefix taken off their paths.
inline std::vector<ContentFile> files_under(std::string_view prefix, ContentOrigin origin) {
  std::vector<ContentFile> out;
  for (const BuiltinFile& f : test_files()) {
    if (f.name.substr(0, prefix.size()) == prefix) {
      out.push_back(ContentFile{std::string(f.name.substr(prefix.size())), std::string(f.text), origin});
    }
  }
  return out;
}

// The rows of the personas alone: the index holds the characters' too (NPC §4.5), and more as they are written.
inline std::size_t persona_rows(const std::vector<PersonaRow>& rows) {
  const auto of = std::count_if(rows.begin(), rows.end(), [](const PersonaRow& r) { return !r.character; });
  return static_cast<std::size_t>(of);
}

// The shipped content with the test overrides after it: the test persona bound to the fake game's row 81100. The
// shipped characters' index is left out, so that the cast is hers alone.
inline std::vector<ContentFile> content_with_overrides() {
  std::vector<ContentFile> files = builtin_content();
  std::erase_if(files, [](const ContentFile& f) { return f.path == "identity/characters.toml"; });
  for (ContentFile& f : files_under("tests/scenarios/talk/overrides/", ContentOrigin::Override)) files.push_back(std::move(f));
  return files;
}

// The shipped content with the pilots' overrides after it: the test persona on row 81100, the shipped pilots on theirs.
inline std::vector<ContentFile> pilot_content() {
  std::vector<ContentFile> files = builtin_content();
  for (ContentFile& f : files_under("tests/scenarios/talk/pilot-overrides/", ContentOrigin::Override)) {
    files.push_back(std::move(f));
  }
  return files;
}

inline std::string_view test_file(std::string_view path) {
  for (const BuiltinFile& f : test_files()) {
    if (f.name == path) return f.text;
  }
  return {};
}

}  // namespace en::core::test
