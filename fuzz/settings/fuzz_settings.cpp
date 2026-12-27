// en_fuzz_settings: the shell's settings.toml, which a player may edit by hand and the pages write into (settings.hpp).
// The input is the file. A finding, besides an exception and any sanitizer report: a refusal that names nothing, or a
// page's change let into a refused file; or, for a file that is taken, the values the pages show, written back into it
// whole, that are refused or read again as others.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "en/shell/settings.hpp"

namespace {

using namespace en::shell;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

void one(std::string_view text, bool probe) {
  const LoadedSettings read = parse_settings(text, probe);
  const std::vector<SettingsEdit> shown = page_values(read.settings);
  const EditedSettings kept = edit_settings(text, shown, probe);
  if (read.refused) {
    if (read.problems.empty()) fail("a refusal that names nothing");
    for (const SettingsProblem& p : read.problems) {
      if (p.problem.empty()) fail("a problem without words");
    }
    if (kept.ok) fail("a refused file written over");
    return;
  }
  if (!read.problems.empty()) fail("a file that is taken, with problems");
  if (!kept.ok) fail("the pages' own values can't be written back");
  const LoadedSettings again = parse_settings(kept.text, probe);
  if (again.refused) fail("the file written back is refused");
  if (page_values(again.settings) != shown) fail("the pages' values don't come back as they were written");
  if (!changed_by_hand(read.settings, again.settings).empty()) fail("a change by hand where nobody made one");
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const std::string_view text(reinterpret_cast<const char*>(data), size);
  one(text, false);
  one(text, true);
  return 0;
}
