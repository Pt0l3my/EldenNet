// en_fuzz_launcher_files: what the launcher finds on the disk besides its own settings (en_fuzz_launcher_update):
// Steam's list of folders and its note of an installed game (vdf.hpp), the launcher's record of a file it must tidy
// up (appid.hpp), and the answers of a test that a crash cut short (answers.hpp). The first byte says which, by
// thirds; the rest is the text. A finding, besides an exception and any sanitizer report: a text with more keys, or
// nested deeper, than are taken; a refusal without words; a record that, written, reads back as another; or more
// answers than there are steps.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "en/launcher/answers.hpp"
#include "en/launcher/appid.hpp"
#include "en/launcher/vdf.hpp"

namespace {

using namespace en::launcher;

constexpr std::size_t kSteps = 6;
constexpr std::string_view kSum = "0123abcd";  // the seeds' list

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

std::size_t keys_of(const vdf::Node& n, std::size_t depth) {
  if (depth > vdf::kMaxDepth) fail("objects deeper than are taken");
  if (!n.object && !n.children.empty()) fail("a value with keys under it");
  std::size_t all = n.children.size();
  for (const vdf::Node& c : n.children) all += keys_of(c, depth + 1);
  return all;
}

void steam(std::string_view text) {
  const auto tree = vdf::parse(text);
  if (!tree) {
    if (std::string_view(tree.error().problem).empty()) fail("a refusal without words");
    return;
  }
  if (keys_of(*tree, 0) > vdf::kMaxNodes) fail("more keys than are taken");
  for (const char* const key : {"libraryfolders", "AppState", ""}) {
    if (const vdf::Node* const n = vdf::find(*tree, key)) static_cast<void>(vdf::find(*n, "path"));
  }
}

void record(std::string_view text) {
  const auto r = read_state(text);
  if (r && read_state(state_text(r)) != r) fail("a record that doesn't come back as it was written");
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size == 0) return 0;
  const std::string_view text(reinterpret_cast<const char*>(data) + 1, size - 1);
  if (data[0] % 3 == 0) {
    steam(text);
  } else if (data[0] % 3 == 1) {
    record(text);
  } else if (answers_so_far(text, kSum, kSteps).size() >= kSteps) {
    fail("a list that is done, or longer than it is, to go on with");
  }
  return 0;
}
