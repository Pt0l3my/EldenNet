#pragma once
// Which rows of the talk sheet a talk speaks, and which of them a person alone does: their voice is in those rows'
// recordings (0013 §21).
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"

namespace en::dk {

inline constexpr std::size_t kLongestTalkRun = 1'000;       // rows: the one a call names, and those that follow it
inline constexpr std::uint32_t kTalksOfOne = 1'000'000;     // talks whose numbers differ below it are of one speaker, LIKELY

struct NamedRows {
  std::vector<std::int64_t> rows;  // rising, each once, whether the sheet has them or not
  bool unknown = false;            // some call's row isn't known
};
// All that the calls which speak name, whatever the talk asks before them.
[[nodiscard]] NamedRows named_rows(const Talk& talk, const TalkNow& leads);

struct PersonsRows {
  std::uint32_t scripts = 0;       // of the talks, those that `named` has
  std::vector<std::size_t> rows;   // which of the sheet's, rising
};
// The rows that a person's talks name and those that follow each without a gap, up to the first that another speaker's
// talk names: that one and what follows it there are left out. `named` has every talk there is, `talks` the person's.
[[nodiscard]] PersonsRows persons_rows(const std::map<std::uint32_t, std::vector<std::int64_t>>& named,
                                       std::span<const std::uint32_t> talks, std::span<const std::int32_t> sheet);

// Where those rows may be, for somebody who can read the sheet row by row alone: from each that a talk of theirs names
// on, as many as are theirs if the sheet has them. A run ends at the first number that it has no row of.
struct TalkRun {
  std::int32_t first = 0;
  std::uint32_t most = 0;
  friend bool operator==(const TalkRun&, const TalkRun&) = default;
};
struct PersonsRuns {
  std::uint32_t scripts = 0;
  std::vector<TalkRun> runs;  // rising, none reaching into the next
};
[[nodiscard]] PersonsRuns persons_runs(const std::map<std::uint32_t, std::vector<std::int64_t>>& named,
                                       std::span<const std::uint32_t> talks);

// Which talks say which voices (0013 §21.8): of each row that a script names, and of those that follow it without a gap, up
// to the next that any script names. `line` tells a row's voices, 0 or less for none, or nothing for a row that isn't there:
// by the talk sheet or, for somebody who has none, by numbered_line.
using TalksOfVoices = std::map<std::int32_t, std::vector<std::uint32_t>>;  // by the voice; the talks rise
using LineOfRow = std::function<std::optional<std::array<std::int32_t, 2>>(std::int64_t)>;
[[nodiscard]] TalksOfVoices talks_of_voices(const std::map<std::uint32_t, std::vector<std::int64_t>>& named,
                                            const LineOfRow& line);
// A row's voice LIKELY has ten times the row's number (DataPiler's en-0116: 8,885 of 10,307 rows). `voices` rise.
[[nodiscard]] std::optional<std::array<std::int32_t, 2>> numbered_line(std::int64_t row, std::span<const std::int32_t> voices);

}  // namespace en::dk
