#include "en/dk/talk_rows.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <set>

#include "talk_calls.hpp"
#include "talk_through.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

// The place of a call's number when the call asks first (TalkNow::if_bank): one further on.
std::optional<std::size_t> first_of(const Talk::Call& c, const TalkNow& leads, std::int32_t bank, std::int32_t kind) {
  if (bank == 0 || c.kind != kind) return std::nullopt;
  if (c.bank == bank) return 0;
  return leads.if_bank != 0 && c.bank == leads.if_bank && bank == kTalkDoes ? std::optional<std::size_t>(1) : std::nullopt;
}

}  // namespace

NamedRows named_rows(const Talk& talk, const TalkNow& leads) {
  NamedRows out;
  std::set<std::int64_t> rows;
  go_through_talk(
      talk, TalkMachines(talk),
      [&](std::uint32_t which, const TalkWords::Given& numbers) {
        const auto place = first_of(talk.calls()[which], leads, leads.says_bank, leads.says_kind);
        if (!place || *place >= numbers.size()) return;
        if (const auto& n = numbers[*place]) rows.insert(*n);
        else out.unknown = true;
      },
      [](const TalkWords&) {});
  out.rows.assign(rows.begin(), rows.end());
  return out;
}

TalksOfVoices talks_of_voices(const std::map<std::uint32_t, std::vector<std::int64_t>>& named, const LineOfRow& line) {
  std::set<std::int64_t> starts;
  for (const auto& [talk, rows] : named) starts.insert(rows.begin(), rows.end());
  TalksOfVoices out;
  for (const auto& [talk, rows] : named) {
    for (const std::int64_t start : rows) {
      auto voices = line(start);
      for (std::int64_t n = 1; voices; ++n) {
        for (const std::int32_t voice : *voices) {
          if (voice <= 0) continue;
          std::vector<std::uint32_t>& of = out[voice];
          if (of.empty() || of.back() != talk) of.push_back(talk);  // the talks come rising
        }
        if (n == std::int64_t{kLongestTalkRun} || starts.contains(start + n)) break;
        voices = line(start + n);
      }
    }
  }
  return out;
}

std::optional<std::array<std::int32_t, 2>> numbered_line(std::int64_t row, std::span<const std::int32_t> voices) {
  if (row <= 0 || row > std::numeric_limits<std::int32_t>::max() / 10) return std::nullopt;
  const auto voice = static_cast<std::int32_t>(row * 10);
  if (!std::binary_search(voices.begin(), voices.end(), voice)) return std::nullopt;
  return std::array<std::int32_t, 2>{voice, 0};
}

}  // namespace en::dk
