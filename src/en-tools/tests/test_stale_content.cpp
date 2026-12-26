// Whether a program's built-in content is that of the tree (stale_content.hpp).
#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "en/core/core.hpp"
#include "stale_content.hpp"

namespace fs = std::filesystem;
using namespace en::tools;

TEST_CASE("the content built into a program is that of the tree it was built from, and a change of either is named") {
  CHECK(stale_content(EN_TOOLS_CONTENT) == std::vector<std::string>{});
  CHECK(stale_note({}).empty());

  const fs::path mine = fs::path(EN_TOOLS_WORK) / "stale";
  fs::remove_all(mine);
  std::string changed, gone;
  for (const en::core::ContentFile& f : en::core::builtin_content()) {
    const fs::path to = mine / fs::path(f.path);
    fs::create_directories(to.parent_path());
    if (gone.empty() && f.path.starts_with("personas/")) {
      gone = f.path;
      continue;
    }
    std::ofstream out(to, std::ios::binary);
    out << f.text;
    if (changed.empty() && f.path.starts_with("prompts/")) {
      changed = f.path;
      out << "One line more.\n";
    }
  }
  std::ofstream(mine / "personas" / "somebody_new.toml") << "schema = 1\n";
  std::ofstream(mine / "personas" / "README.md") << "Not content.\n";
  std::vector<std::string> want{changed, gone, "personas/somebody_new.toml"};
  std::sort(want.begin(), want.end());
  const std::vector<std::string> found = stale_content(mine);
  CHECK(found == want);
  CHECK(stale_note(found).find("3 files") != std::string::npos);
  CHECK(stale_note(found).find(want.front()) != std::string::npos);
  CHECK(stale_content(mine / "nowhere").empty());
  fs::remove_all(mine);
}
