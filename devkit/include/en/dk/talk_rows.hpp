#pragma once
// Which rows of the talk sheet a talk speaks, and which of them a person alone does: their voice is in those rows'
// recordings (0013 §21).
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk.hpp"

namespace en::dk {

inline constexpr std::size_t kLongestTalkRun = 1'000;       // rows that follow the one a call names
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

}  // namespace en::dk
