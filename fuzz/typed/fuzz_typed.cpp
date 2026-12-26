// en_fuzz_typed: the Tarnished's line, from the box or from the browser, as the core takes it before any prompt has it:
// made safe (conversation.hpp's clean_line), then read for a deed no talk can do (asked_deed.hpp) and for the player's
// own harm (own_harm.hpp), whose signs are matched word by word. The input is the line. A finding, besides an exception
// and any sanitizer report: a cleaned line past its limits, with a control character, a space at an end or two on end,
// or one that a second cleaning changes; or a reading that differs from one time to the next.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

#include "en/core/asked_deed.hpp"
#include "en/core/conversation.hpp"
#include "en/core/own_harm.hpp"
#include "en/proto/ui.hpp"

namespace {

using namespace en::core;

[[noreturn]] void fail(const char* what) {
  std::fprintf(stderr, "finding: %s\n", what);
  std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const std::string_view typed(reinterpret_cast<const char*>(data), size);
  const std::string line = clean_line(typed);
  if (line.size() > en::proto::kLineMaxBytes) fail("a line past its size");
  std::size_t chars = 0;
  for (const char c : line) {
    const auto b = static_cast<unsigned char>(c);
    if (b < 0x20 || b == 0x7F) fail("a control character in a line");
    chars += (b & 0xC0) != 0x80 ? 1 : 0;
  }
  if (chars > en::proto::kLineMaxChars) fail("a line of too many characters");
  if (line.starts_with(' ') || line.ends_with(' ')) fail("a space at a line's end");
  if (line.find("  ") != std::string::npos) fail("two spaces on end");
  if (clean_line(line) != line) fail("a line that a second cleaning changes");
  if (asked_deed(line) != asked_deed(line) || speaks_of_own_harm(line) != speaks_of_own_harm(line)) {
    fail("a line read in two ways");
  }
  // And as it was typed: nothing says that whoever calls them next has cleaned it.
  static_cast<void>(asked_deed(typed));
  static_cast<void>(speaks_of_own_harm(typed));
  return 0;
}
