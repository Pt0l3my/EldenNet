#include "en/dk/talk_rows.hpp"

#include <algorithm>
#include <iterator>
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

// The rows that the person's talks name, and those that another speaker's do.
struct Whose {
  std::uint32_t scripts = 0;
  std::set<std::int64_t> theirs, others;

  Whose(const std::map<std::uint32_t, std::vector<std::int64_t>>& named, std::span<const std::uint32_t> talks) {
    for (const auto& [talk, rows] : named) {
      const auto same = [&](std::uint32_t t) { return t / kTalksOfOne == talk / kTalksOfOne; };
      if (std::find(talks.begin(), talks.end(), talk) != talks.end()) {
        ++scripts;
        theirs.insert(rows.begin(), rows.end());
      } else if (std::none_of(talks.begin(), talks.end(), same)) {
        others.insert(rows.begin(), rows.end());
      }
    }
  }
};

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

PersonsRows persons_rows(const std::map<std::uint32_t, std::vector<std::int64_t>>& named,
                         std::span<const std::uint32_t> talks, std::span<const std::int32_t> sheet) {
  const Whose whose(named, talks);
  PersonsRows out;
  out.scripts = whose.scripts;
  std::size_t run = 0;  // how many rows after a named one; 0: in no run of theirs
  for (std::size_t i = 0; i < sheet.size(); ++i) {
    const std::int64_t row = sheet[i];
    const bool follows = run != 0 && run < kLongestTalkRun && row == std::int64_t{sheet[i - 1]} + 1;
    run = whose.others.contains(row) ? 0 : whose.theirs.contains(row) ? 1 : follows ? run + 1 : 0;
    if (run != 0) out.rows.push_back(i);
  }
  return out;
}

PersonsRuns persons_runs(const std::map<std::uint32_t, std::vector<std::int64_t>>& named, std::span<const std::uint32_t> talks) {
  constexpr std::int64_t kLast = std::numeric_limits<std::int32_t>::max();
  const Whose whose(named, talks);
  PersonsRuns out;
  out.scripts = whose.scripts;
  for (auto at = whose.theirs.upper_bound(0); at != whose.theirs.end() && *at <= kLast; ++at) {
    if (whose.others.contains(*at)) continue;
    std::int64_t end = std::min(*at + std::int64_t{kLongestTalkRun}, kLast + 1);
    if (const auto next = std::next(at); next != whose.theirs.end()) end = std::min(end, *next);
    if (const auto next = whose.others.upper_bound(*at); next != whose.others.end()) end = std::min(end, *next);
    out.runs.push_back({static_cast<std::int32_t>(*at), static_cast<std::uint32_t>(end - *at)});
  }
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
