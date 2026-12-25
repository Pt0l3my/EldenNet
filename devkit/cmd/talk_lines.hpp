#pragma once
// The numbers of the spoken lines that EldenNet's reader met in play, out of Lodestar's reports on the player's PC, for
// the check that the game's own text has them (WHY§1265). The numbers stay in memory: a report or a log gets counts.
#include <cstdint>
#include <filesystem>
#include <vector>

namespace en::dk::cmd {

struct TalkLines {
  bool place = false;            // the place itself was there
  std::uint64_t files = 0;       // reports that were there
  std::uint64_t refused = 0;     // of them, those that can't be read as one
  std::uint64_t with_lines = 0;  // of them, those that tell a line
  std::uint64_t odd = 0;         // line numbers that no table could hold
  bool cut = false;              // the search ended at a limit
  std::vector<std::int32_t> numbers;  // sorted, each once
};

// `place` is a report, or a folder in which every lodestar-found*.json is one, also in the folders within it down to
// six deep. No other file is opened. Nothing there is no fault: no reports.
[[nodiscard]] TalkLines find_talk_lines(const std::filesystem::path& place);

}  // namespace en::dk::cmd
