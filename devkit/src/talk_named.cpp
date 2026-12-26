#include "en/dk/talk_named.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

#include "talk_calls.hpp"
#include "talk_through.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

using Given = TalkWords::Given;
using Questions = std::set<std::int64_t>;

constexpr std::int64_t kAsksFlag = 15;       // the question whether a flag is set
constexpr std::size_t kMostQuestions = 64;   // kinds of them, that are kept of one state

Questions asked(const TalkWords& words) {
  Questions out;
  if (!words.asked.empty()) out.insert(kAsksFlag);
  for (const auto& [question, with] : words.questions) {
    if (out.size() < kMostQuestions) out.insert(question);
  }
  return out;
}

// What a script asks before each of its calls.
class Before {
 public:
  Before(const Talk& talk, std::uint64_t& left) : talk_(talk), machines_(talk), left_(left) {
    into_.resize(talk.states().size()), of_.resize(talk.calls().size()), begun_.resize(talk.states().size(), Talk::kNone);
    for (std::uint32_t m = 0; m < talk.machines().size(); ++m) {
      const Talk::Machine& machine = talk.machines()[m];
      if (machine.begins < begun_.size()) begun_[machine.begins] = m;
      for (std::uint32_t s = machine.states.first; s < machine.states.first + machine.states.count; ++s) state(s);
    }
    callers_.resize(talk.machines().size());
    for (std::uint32_t c = 0; c < talk.calls().size(); ++c) {
      if (const auto m = machines_.of(talk.calls()[c]); m && of_[c].state != Talk::kNone) callers_[*m].push_back(c);
    }
  }

  // Of a call, by its place in talk.calls().
  [[nodiscard]] Questions of(std::uint32_t call) {
    const Place& at = of_[call];
    if (at.state == Talk::kNone || !at.asked.empty()) return at.asked;
    Questions out;
    std::set<std::uint32_t> seen;
    std::vector<std::uint32_t> next{at.state};
    const auto from = [&](const Place& p) {
      if (p.asked.empty()) {
        next.push_back(p.state);
      } else {
        out.insert(p.asked.begin(), p.asked.end());
      }
    };
    while (!next.empty()) {
      const std::uint32_t s = next.back();
      next.pop_back();
      if (!seen.insert(s).second) continue;
      if (left_ < into_[s].size() + 1) return cut_short_ = true, out;
      left_ -= into_[s].size() + 1;
      for (const Place& p : into_[s]) from(p);
      if (begun_[s] == Talk::kNone) continue;
      for (const std::uint32_t c : callers_[begun_[s]]) {
        if (left_ == 0) return cut_short_ = true, out;
        --left_, from(of_[c]);
      }
    }
    return out;
  }
  [[nodiscard]] bool cut_short() const noexcept { return cut_short_; }

 private:
  struct Place {
    std::uint32_t state = Talk::kNone;
    Questions asked;  // there, up to this place
  };

  void put(const Talk::Range& calls, std::uint32_t s, const Questions& questions) {
    for (std::uint32_t i = 0; i < calls.count; ++i) {
      if (calls.first + i < of_.size()) of_[calls.first + i] = {s, questions};
    }
  }
  void state(std::uint32_t s) {
    const Talk::State& its = talk_.states()[s];
    const Given none;
    TalkWords words(none);  // what they are handed doesn't change what they ask
    std::vector<std::pair<Talk::Range, std::uint32_t>> lists{{its.branches, 0}};
    std::set<std::uint32_t> seen;
    while (!lists.empty()) {
      auto& [list, at] = lists.back();
      if (at == list.count) {
        lists.pop_back();
        continue;
      }
      const std::uint32_t b = talk_.ways_on()[list.first + at++];
      if (!seen.insert(b).second) continue;
      const Talk::Branch& branch = talk_.branches()[b];
      static_cast<void>(words.work_out(branch.words));
      const Questions so_far = asked(words);
      if (left_ < so_far.size() + 1) {
        cut_short_ = true;
        break;
      }
      left_ -= so_far.size() + 1;
      put(branch.calls, s, so_far);
      if (branch.to < into_.size()) into_[branch.to].push_back({s, so_far});
      if (branch.within.count != 0) lists.emplace_back(branch.within, 0);
    }
    put(its.begins, s, {}), put(its.lasts, s, {});
    put(its.ends, s, asked(words));  // on the way out, whichever branch it is
  }

  const Talk& talk_;
  const TalkMachines machines_;
  std::uint64_t& left_;
  std::vector<std::vector<Place>> into_;            // of a state: from where a branch leads to it
  std::vector<Place> of_;                           // of a call
  std::vector<std::uint32_t> begun_;                // of a state: the machine that begins with it
  std::vector<std::vector<std::uint32_t>> callers_;  // of a machine: the calls of it
  bool cut_short_ = false;
};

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
    Before before(talk, max_work);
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
      const Questions its = asked(own), rest = before.of(which);
      step.own.assign(its.begin(), its.end()), step.asks.assign(rest.begin(), rest.end());
      const auto of = whose.find(t.number);
      if (of == whose.end()) {
        here[step].insert(which);
        return;
      }
      step.another = false;
      for (const std::uint32_t person : of->second) step.person = person, here[step].insert(which);
    };
    go_through_talk(talk, TalkMachines(talk), take, [](const TalkWords&) {});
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
