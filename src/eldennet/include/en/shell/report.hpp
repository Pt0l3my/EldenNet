#pragma once
// What the DLL knows that a bug report must not hold (Tools › Bug report; PAGES §4.6.8, PV2, PV5, PV7), taken out of a
// foreign text on its way into it: the names the PC knows its user and itself by, the playthrough's name and the hosts
// of the player's own model servers. The keys' values are the model client's (win/ai.cpp); a path's, an address's and
// an account number's shape is en-overlay's (space.hpp). Nothing here says what it found.
#include <string>
#include <string_view>
#include <vector>

namespace en::shell {

struct ReportNever {
  std::vector<std::string> names;  // as report_names gives them
  std::vector<std::string> hosts;  // as report_host gives them
  std::string tarnished;           // the playthrough's name; empty before one
};

// The names to look for, of those the PC gives (its user's, its own, its domain's, the home folder's): each as it is
// and, of one of several words, each word of three bytes or more, the longest first (a name of several words is replaced
// whole). A name of one byte is not looked for, and neither is one that says nothing of anybody ("User", "Admin", "PC"):
// the report's own words may hold it.
[[nodiscard]] std::vector<std::string> report_names(const std::vector<std::string>& given);

// The host of a server's base address, "llm.example.net" of "http://llm.example.net:8080/v1"; empty for this PC's own
// ("localhost") and where there is none.
[[nodiscard]] std::string report_host(std::string_view base_url);

// The text with each of them replaced: a name and a host by "redacted", the playthrough's name by kNameMask
// (workshop.hpp). Each counts as a word of its own, in either case of its ASCII letters.
[[nodiscard]] std::string report_masked(std::string_view text, const ReportNever& never);

// The name a saved report takes: `file` itself, or, where n - 1 others of the day stand, "-<n>" before its ".txt".
[[nodiscard]] std::string report_file(std::string_view file, int n);

}  // namespace en::shell
