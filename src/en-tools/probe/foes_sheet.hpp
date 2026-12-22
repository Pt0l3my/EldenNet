// The contact sheet of a run of the foes watch (plan 19; the owner's "Propose contact sheet", Engine's K289): one
// static page that lays each picture beside the row of the report it was taken for, for the tester's look before
// sending. It is made from two things only: the report's moment rows and the names in the pictures' folder. No
// picture is read. The page holds numbers and our own labels and nothing else: every number is written anew from
// the number read, every label is one of our own list or left out, and a link names only a file that passes the
// pictures' own name rule (en-proto's shot_parts: no separator, no "..", nothing else). No script, no outside
// resource, no network. It stays on the tester's PC.
//
// This folder (src/en-tools/probe) is compiled into the command-line tool only in a tree with the probe option on,
// as the launcher's capture is, so that no release tool carries the command; the tests compile this file themselves.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace en::tools {

// The page's fixed name, beside the report, and the pictures' folder beside both, as the launcher names it.
inline constexpr std::string_view kFoesSheetFile = "foes-sheet.html";
inline constexpr std::string_view kFoesSheetShots = "shots";
// The most names of a folder a sheet looks at (a run keeps 1,200 pictures at most), and the most rows.
inline constexpr std::size_t kFoesSheetNames = 4096;
inline constexpr std::size_t kFoesSheetRows = 4096;

struct FoesSheetCounts {
  std::uint32_t rows = 0;     // the report's moment rows on the page
  std::uint32_t told = 0;     // of them, told to the launcher
  std::uint32_t linked = 0;   // rows with their picture beside them
  std::uint32_t bare = 0;     // told rows with no picture in the folder
  std::uint32_t names = 0;    // names looked at
  std::uint32_t refused = 0;  // names that fail the rule: left out, never linked
  std::uint32_t loose = 0;    // names that pass and are no row's (the test picture among them): in their own list
  std::uint32_t more = 0;     // names and rows past the most a sheet takes: left out
};

struct FoesSheet {
  bool ok = false;
  std::string error;  // why there is no page, in our own words
  std::string html;
  FoesSheetCounts counts;
};

// The page for a report's text and a folder's names. A report that does not parse, or has no moment rows' array,
// gives no page.
[[nodiscard]] FoesSheet foes_sheet(std::string_view report, std::span<const std::string> names);

}  // namespace en::tools
