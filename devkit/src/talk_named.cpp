#include "en/dk/talk_named.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

#include "talk_before.hpp"
#include "talk_calls.hpp"
#include "talk_through.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

using Given = TalkWords::Given;
using Questions = std::set<std::int64_t>;

constexpr std::size_t kMostQuestions = 64;  // kinds of them, that are kept of one step

Questions asked(std::span<const TalkHeld> asks) {
  Questions out;
  for (const TalkHeld& h : asks) {
    if (out.size() < kMostQuestions) out.insert(h.question);
  }
  return out;
}

bool holds(std::span<const std::int32_t> sorted, std::int64_t n) {
  return n >= INT32_MIN && n <= INT32_MAX && std::binary_search(sorted.begin(), sorted.end(), static_cast<std::int32_t>(n));
}

}  // namespace

bool may_be_named(const StepKind& kind, const TalkNow& leads) noexcept {
  if (kind.bank != kTalkDoes && (leads.if_bank == 0 || kind.bank != leads.if_bank)) return false;
  if (kind.kind == leads.says_kind || kind.kind == kTalkSetFlag) return false;
  return std::none_of(leads.choices.begin(), leads.choices.end(),
                      [&](const TalkChoice& c) { return kind.kind == c.offers; });
}

NamedSteps find_named_steps(std::span<const TalkToCount> talks, const NamedStepsAsk& ask, std::uint64_t max_work) {
  NamedSteps out;
  std::map<StepKind, std::uint32_t> turns;
  for (std::uint32_t k = 0; k < ask.kinds.size(); ++k) {
    if (may_be_named(ask.kinds[k], ask.leads)) turns.try_emplace(ask.kinds[k], k);
  }
  std::map<std::uint32_t, std::set<std::uint32_t>> whose;  // by a talk's number
  for (const PersonsTalk& p : ask.people) whose[p.talk].insert(p.person);
  std::map<NamedStep, std::pair<std::uint32_t, std::uint32_t>> all;
  for (const TalkToCount& t : talks) {
    const Talk& talk = *t.talk;
    const auto turn_of = [&](const Talk::Call& c) { return turns.find({c.bank, c.kind}); };
    if (std::none_of(talk.calls().begin(), talk.calls().end(), [&](const Talk::Call& c) { return turn_of(c) != turns.end(); })) {
      continue;
    }
    ++out.scripts;
    const TalkMachines machines(talk);
    TalkBefore before(talk, machines, ask.leads, max_work);
    std::map<NamedStep, std::set<std::uint32_t>> here;
    const auto take = [&](std::uint32_t which, const Given& numbers) {
      const Talk::Call& c = talk.calls()[which];
      const auto turn = turn_of(c);
      if (turn == turns.end()) return;
      NamedStep step;
      step.turn = turn->second, step.takes = c.numbers.count;
      for (std::size_t n = 0; n < std::min(NamedStep::kNumbers, numbers.size()); ++n) {
        if (!numbers[n]) continue;
        if (holds(ask.rows, *numbers[n]) || holds(ask.texts, *numbers[n])) {
          step.held |= 1u << n;
        } else {
          step.numbers[n] = numbers[n];
        }
      }
      const Given none;
      TalkWords own(none);
      if (c.bank == ask.leads.if_bank && c.numbers.count != 0) {
        static_cast<void>(own.work_out(talk.numbers()[c.numbers.first]));
      }
      const Questions its = asked(own.held);
      Questions rest;
      before.each(which, [&](const TalkBefore::Place& p, bool) { rest.merge(asked(before.asks(p))); });
      step.own.assign(its.begin(), its.end()), step.asks.assign(rest.begin(), rest.end());
      const auto of = whose.find(t.number);
      if (of == whose.end()) {
        here[step].insert(which);
        return;
      }
      step.another = false;
      for (const std::uint32_t person : of->second) step.person = person, here[step].insert(which);
    };
    go_through_talk(talk, machines, take, [](const TalkWords&) {});
    out.cut_short |= before.cut_short();
    for (const auto& [step, calls] : here) {
      auto& [scripts, times] = all[step];
      ++scripts, times += static_cast<std::uint32_t>(calls.size());
    }
  }
  for (auto& [step, n] : all) out.steps.push_back({step, n.first, n.second});  // by kind, and another's last
  return out;
}

}  // namespace en::dk
