#include "en/core/talk_rows.hpp"

#include <algorithm>
#include <utility>

namespace en::core {

namespace {

// Every run of blanks one space, none at the ends.
std::string on_one_line(std::string_view s) {
  std::string out;
  for (const char c : s) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (!out.empty() && out.back() != ' ') out += ' ';
    } else {
      out += c;
    }
  }
  if (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

}  // namespace

std::string_view to_string(TalkRow::Leads l) noexcept {
  switch (l) {
    case TalkRow::Leads::Unknown: return "unknown";
    case TalkRow::Leads::Talk: return "talk";
    case TalkRow::Leads::Shop: return "shop";
    case TalkRow::Leads::Sell: return "sell";
    case TalkRow::Leads::Other: return "other";
    case TalkRow::Leads::Leave: return "leave";
  }
  return "unknown";
}

std::vector<TalkRow> offered(std::vector<TalkRow> rows) {
  std::vector<TalkRow> out;
  for (TalkRow& r : rows) {
    if (r.leads == TalkRow::Leads::Leave || out.size() == kTalkRowsMost) continue;
    r.words = on_one_line(r.words);
    if (r.words.empty() || r.words.size() > kTalkRowBytes) continue;
    if (std::any_of(out.begin(), out.end(), [&](const TalkRow& o) { return o.words == r.words; })) continue;
    out.push_back(std::move(r));
  }
  return out;
}

}  // namespace en::core
