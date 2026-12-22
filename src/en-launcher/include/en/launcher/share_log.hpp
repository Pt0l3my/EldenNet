#pragma once
// A log as it leaves the PC (the owner's O228; Engine's K377): what a tester sends back of a round is files, never lines
// copied from a console, and a log among them holds no path and no name of theirs. The two logs hold numbers and fixed
// words by their making (win.hpp, logline.hpp); this is the check behind that, on the copy that is sent.
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace en::launcher {

struct SharedLog {
  std::string text;          // the log, each private line replaced by kWithheldLine
  std::size_t withheld = 0;  // how many were
};

inline constexpr std::string_view kWithheldLine = "(a line withheld: it held a path, an address or a name)";

// The log with every line withheld that holds a path of a PC (a drive's, a share's, a home folder's), an address
// ("://"), a Steam account's number, or one of `names` (the user's, the PC's) as a word of its own, in any case. A name
// of fewer than two bytes is not looked for. The rest is unchanged, byte for byte.
[[nodiscard]] SharedLog log_to_share(std::string_view log, std::span<const std::string> names);

}  // namespace en::launcher
