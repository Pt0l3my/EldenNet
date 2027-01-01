#include "choices.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "asked.hpp"
#include "en/dk/talk_choices.hpp"
#include "en/dk/talk_leads.hpp"

namespace en::dk::child {
namespace {

using messages::ChoicesFound;
using Leads = ChoicesFound::Leads;

Leads word(TalkChoices::Leads leads) noexcept {
  switch (leads) {
    case TalkChoices::Leads::Unknown: return Leads::Unknown;
    case TalkChoices::Leads::Lines: return Leads::Lines;
    case TalkChoices::Leads::List: return Leads::List;
    case TalkChoices::Leads::Leaves: return Leads::Leaves;
    case TalkChoices::Leads::Nothing: return Leads::Nothing;
    case TalkChoices::Leads::Calls: return Leads::Calls;
  }
  return Leads::Unknown;
}

// What may be either holds for the lists, whatever it is just now: only an answer that stays is of use.
TalkNow now_of(const messages::Choices& q) {
  TalkNow now = talk_leads();
  now.flag = flags_of(q);
  now.answers.clear(), now.clocks.clear();
  for (const auto& k : q.known) {
    if (std::find(now.passing.begin(), now.passing.end(), k.question) != now.passing.end()) continue;
    now.answers.push_back({k.question, k.with, false});
  }
  return now;
}

// Fills an answer up to its limits, in the order of the walk: a list comes after those that lead to it.
class Filling {
 public:
  Filling(ChoicesFound& out, const MenuWords& words) : out_(out), words_(words) {}

  void add(const TalkChoices::List& list) {
    place_.push_back(kNowhere);
    if (out_.lists.size() == messages::kMostLists) return left_out();
    ChoicesFound::List to;
    to.mark = list.mark, to.box = list.box, to.first = list.first;
    if (list.says) to.says = fits<std::int32_t>(*list.says);
    for (const auto& [other, answer] : list.under) {
      const auto its = fits<std::int32_t>(answer);
      if (other >= place_.size() || place_[other] == kNowhere || !its) left_out();
      else if (under_ == messages::kMostUnder) left_out();
      else to.under.push_back({place_[other], *its}), ++under_;
    }
    if (!to.first && to.under.empty()) return left_out();
    for (const TalkChoices::Row& r : list.rows) add(to, r);
    if (to.rows.empty()) return left_out();
    if (to.says) to.words = words(*to.says, std::any_of(to.rows.begin(), to.rows.end(), [](const auto& r) { return r.sure; }));
    place_.back() = static_cast<std::uint32_t>(out_.lists.size());
    out_.lists.push_back(std::move(to));
  }

 private:
  static constexpr std::uint32_t kNowhere = 0xffff'ffff;

  void left_out() { out_.more = true; }

  void add(ChoicesFound::List& to, const TalkChoices::Row& from) {
    const auto answer = fits<std::int32_t>(from.answer);
    if (!answer || rows_ == messages::kMostRows) return left_out();
    ++rows_;
    ChoicesFound::Row row;
    row.answer = *answer, row.sure = from.sure, row.leads = word(from.leads);
    if (from.text) row.text = fits<std::int32_t>(*from.text);
    for (const std::int64_t question : from.asks) {
      const auto its = fits<std::uint32_t>(question);
      if (!its || row.asks.size() == messages::kMostRowAsks || asks_ == messages::kMostRowsAsk) left_out();
      else row.asks.push_back(*its), ++asks_;
    }
    for (const TalkChoices::Opens& o : from.opens) {
      const auto kind = fits<std::uint32_t>(o.kind);
      const auto first = fits<std::int32_t>(o.first), last = fits<std::int32_t>(o.last);
      if (!kind || !first || !last || opens_ == messages::kMostOpens) left_out();
      else row.opens.push_back({*kind, *first, *last, o.sure}), ++opens_;
    }
    if (row.text) row.words = words(*row.text, row.sure);
    to.rows.push_back(std::move(row));
  }

  // Words that don't fit are missed where they are certain to be needed.
  std::string words(std::int32_t text, bool sure = true) {
    auto out = words_(text).value_or("");
    if (out.size() <= messages::kMostRowWords) return out;
    if (sure) left_out();
    return {};
  }

  ChoicesFound& out_;
  const MenuWords& words_;
  std::vector<std::uint32_t> place_;  // in the answer, of each list so far
  std::size_t rows_ = 0, under_ = 0, asks_ = 0, opens_ = 0;
};

}  // namespace

ChoicesFound choices_of(const Talk& talk, std::uint32_t number, const messages::Choices& question, const MenuWords& words) {
  // Sixty rows with ten states behind each take 70'000. A script made to take long costs some tenths of a second with this
  // limit, and gives what was found until then.
  TalkChoiceLimits limits;
  limits.max_work = 5'000'000;
  const TalkChoices all = talk_choices(talk, now_of(question), limits);
  ChoicesFound out;
  out.id = question.id, out.of = messages::LinesFound::Of::Talk, out.talk = number;
  out.more = all.cut_short || all.unsaid;
  Filling filling(out, words);
  for (const TalkChoices::List& list : all.lists) filling.add(list);
  for (const std::uint32_t flag : all.needs) {
    if (out.needs.size() == messages::kMostFlags) {
      out.more = true;
      break;
    }
    out.needs.push_back(flag);
  }
  return out;
}

}  // namespace en::dk::child
