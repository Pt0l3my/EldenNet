#include "next.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "en/dk/talk_flags.hpp"
#include "en/dk/talk_leads.hpp"

namespace en::dk::child {
namespace {

using messages::LinesFound;
using Why = LinesFound::Why;

Why word(TalkHalt why) noexcept {
  switch (why) {
    case TalkHalt::Over: return Why::Over;
    case TalkHalt::Again: return Why::Again;
    case TalkHalt::Round: return Why::Round;
    case TalkHalt::Waits: return Why::Waits;
    case TalkHalt::Asks: return Why::Asks;
    case TalkHalt::Flag: return Why::Flag;
    case TalkHalt::Unclear: return Why::Unclear;
    case TalkHalt::Odd: return Why::Odd;
    case TalkHalt::TooLong: return Why::TooLong;
    case TalkHalt::Choice: return Why::Choice;
  }
  return Why::Unclear;
}

template <class To>
std::optional<To> fits(std::int64_t n) noexcept {
  if (n < static_cast<std::int64_t>(std::numeric_limits<To>::min()) ||
      n > static_cast<std::int64_t>(std::numeric_limits<To>::max())) {
    return std::nullopt;
  }
  return static_cast<To>(n);
}

bool has(const std::vector<std::uint32_t>& rising, std::uint32_t n) {
  return std::binary_search(rising.begin(), rising.end(), n);
}

struct Told {
  std::vector<std::uint32_t> lines;
  Why why = Why::Over;
  std::optional<std::uint32_t> asks;
  bool cut = false;  // there are more lines than an answer may have
};
// A run's lines from one of them on, up to the first that isn't known or is one too many.
Told told(const NextLines& run, std::size_t from) {
  Told out{{}, word(run.why), {}, false};
  if (out.why == Why::Asks || out.why == Why::Flag) {
    out.asks = fits<std::uint32_t>(run.asks);
    if (!out.asks) out.why = Why::Unclear;
  }
  for (std::size_t i = from; i < run.lines.size(); ++i) {
    const auto& number = run.lines[i].number;
    if (number && *number <= 0) continue;  // no row: nothing is said
    const auto row = number ? fits<std::int32_t>(*number) : std::nullopt;
    if (!row) return {std::move(out.lines), Why::Unclear, {}, false};
    if (out.lines.size() == messages::kMostLines) return {std::move(out.lines), Why::TooLong, {}, true};
    out.lines.push_back(static_cast<std::uint32_t>(*row));
  }
  return out;
}

// The lines behind the last answer that the player gave: what stands before it has been said. A run that comes to its end
// or stays before that choice took another way than the game did, and what it says is nothing to go by.
Told since_last_choice(const NextLines& run, std::size_t chosen) {
  if (run.choices == chosen) return told(run, run.since);
  Told out = told(run, run.lines.size());
  if (out.why == Why::Over || out.why == Why::Again || out.why == Why::Round || out.why == Why::Waits) out.why = Why::Elsewhere;
  return out;
}

// What is asked where the run stays, with no number above kMostWith.
std::vector<LinesFound::Stay> stays(const Talk& talk, const NextLines& run, bool& more) {
  using How = LinesFound::Stay::How;
  static_assert(static_cast<int>(How::Bare) == static_cast<int>(TalkHow::Bare));
  std::map<std::tuple<bool, std::uint32_t, How, std::optional<std::uint32_t>>, std::uint32_t> all;
  for (const TalkStay& s : asked_where_it_stays(talk, run.out, run.round)) {
    const auto question = fits<std::uint32_t>(s.question);
    if (!question) continue;
    std::optional<std::uint32_t> with;
    if (s.with && *s.with >= 0 && *s.with <= messages::kMostWith) {
      const auto whole = static_cast<std::uint32_t>(*s.with);
      if (static_cast<double>(whole) == *s.with) with = whole;
    }
    all[{s.calling, *question, static_cast<How>(s.how), with}] += s.times;
  }
  std::vector<LinesFound::Stay> out;
  for (const auto& [what, times] : all) {
    if (out.size() == messages::kMostStays) {
      more = true;
      break;
    }
    const auto& [calling, question, how, with] = what;
    out.push_back({calling, question, how, with, times});
  }
  return out;
}

TalkNow now_of(const messages::Lines& q) {
  TalkNow now = talk_leads();
  now.flag = [&q](std::uint32_t flag) -> std::optional<bool> {
    if (has(q.on, flag)) return true;
    if (has(q.off, flag)) return false;
    if (flag == kFlagAlwaysOff || flag == kFlagAlwaysOn) return flag == kFlagAlwaysOn;
    return std::nullopt;
  };
  const auto answer = [&now](std::int64_t question, std::int64_t with, bool once) {
    std::erase_if(now.clocks, [&](const TalkClock& c) { return c.question == question; });
    std::erase_if(now.answers, [&](const TalkAnswer& a) { return a.question == question; });
    now.answers.push_back({question, with, once});
  };
  answer(kTalkKeyAsked, 1, true);
  for (const auto& k : q.known) answer(k.question, k.with, k.question == kTalkKeyAsked && k.with != 0);
  now.chosen.assign(q.chosen.begin(), q.chosen.end());
  return now;
}

}  // namespace

LinesFound lines_of(const Talk& talk, std::uint32_t number, const messages::Lines& question) {
  const NextPassages run = next_passages(talk, now_of(question));
  LinesFound out;
  out.id = question.id, out.of = LinesFound::Of::Talk, out.talk = number;
  std::set<std::uint32_t> needs;
  const auto take = [&](const Told& t) {
    out.more = out.more || t.cut;
    if (t.why == Why::Flag) needs.insert(*t.asks);
  };
  Told first = since_last_choice(run.first, question.chosen.size());
  take(first);
  out.lines = std::move(first.lines), out.why = first.why, out.asks = first.asks;
  if (out.why == Why::Waits || out.why == Why::Round) out.stays = stays(talk, run.first, out.more);
  if (out.why == Why::Choice) {
    for (const NextPassages::Behind& b : run.behind) {
      const auto answer = fits<std::int32_t>(b.answer.answer);
      if (!answer || out.behind.size() == messages::kMostOffers) {
        out.more = true;
        continue;
      }
      Told then = told(b.then, b.from);
      take(then);
      const auto text = b.answer.text ? fits<std::int32_t>(*b.answer.text) : std::nullopt;
      out.behind.push_back({*answer, text, then.why, then.asks, std::move(then.lines)});
    }
  }
  // Those that hold the run up come first, should there be too many.
  std::set<std::uint32_t> others;
  // The game's own scripts, of some hundred states, are through long before this limit. One made to take long costs a
  // tenth of a second with it, and gives the flags found until then.
  TalkFlagLimits limits;
  limits.max_work = 10'000'000;
  const TalkFlags listed = list_talk_flags(talk, limits);
  if (listed.read.cut_short) out.more = true;
  for (const TalkFlag& f : listed.flags) {
    const bool known = has(question.on, f.flag) || has(question.off, f.flag) || f.flag == kFlagAlwaysOff ||
                       f.flag == kFlagAlwaysOn;
    if (f.does == TalkFlag::Does::Asks && !known) others.insert(f.flag);
  }
  for (const std::uint32_t flag : others) {
    if (needs.contains(flag)) continue;
    if (needs.size() == messages::kMostFlags) {
      out.more = true;
      break;
    }
    needs.insert(flag);
  }
  out.needs.assign(needs.begin(), needs.end());
  return out;
}

}  // namespace en::dk::child
