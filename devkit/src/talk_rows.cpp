#include "en/dk/talk_rows.hpp"

#include <algorithm>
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

PersonsRows persons_rows(const std::map<std::uint32_t, std::vector<std::int64_t>>& named,
                         std::span<const std::uint32_t> talks, std::span<const std::int32_t> sheet) {
  PersonsRows out;
  std::set<std::int64_t> theirs, others;
  for (const auto& [talk, rows] : named) {
    const auto same = [&](std::uint32_t t) { return t / kTalksOfOne == talk / kTalksOfOne; };
    if (std::find(talks.begin(), talks.end(), talk) != talks.end()) {
      ++out.scripts;
      theirs.insert(rows.begin(), rows.end());
    } else if (std::none_of(talks.begin(), talks.end(), same)) {
      others.insert(rows.begin(), rows.end());
    }
  }
  std::size_t run = 0;  // how many rows after a named one; 0: in no run of theirs
  for (std::size_t i = 0; i < sheet.size(); ++i) {
    const std::int64_t row = sheet[i];
    const bool follows = run != 0 && run < kLongestTalkRun && row == std::int64_t{sheet[i - 1]} + 1;
    run = others.contains(row) ? 0 : theirs.contains(row) ? 1 : follows ? run + 1 : 0;
    if (run != 0) out.rows.push_back(i);
  }
  return out;
}

}  // namespace en::dk
