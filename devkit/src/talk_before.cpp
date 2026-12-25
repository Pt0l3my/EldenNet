#include "talk_before.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

namespace en::dk {
namespace {

// taken(branch, how deep it lies in others) for each branch of a state in the order they are asked, each once, until it
// answers no.
template <class Taken>
void each_branch(const Talk& talk, const Talk::State& of, Taken&& taken) {
  std::vector<std::pair<Talk::Range, std::uint32_t>> lists{{of.branches, 0}};
  std::set<std::uint32_t> seen;
  while (!lists.empty()) {
    auto& [list, at] = lists.back();
    if (at == list.count) {
      lists.pop_back();
      continue;
    }
    const std::uint32_t b = talk.ways_on()[list.first + at++];
    if (!seen.insert(b).second) continue;
    if (!taken(b, lists.size() - 1)) return;
    if (talk.branches()[b].within.count != 0) lists.emplace_back(talk.branches()[b].within, 0);
  }
}

}  // namespace

TalkBefore::TalkBefore(const Talk& talk, const TalkMachines& machines, const TalkNow& leads, std::uint64_t& left)
    : talk_(talk), machines_(machines), leads_(leads), left_(left) {
  asks_.resize(talk.states().size()), into_.resize(talk.states().size());
  begun_.resize(talk.states().size(), Talk::kNone);
  of_.resize(talk.calls().size()), callers_.resize(talk.machines().size());
  find_who_speaks();
  for (std::uint32_t m = 0; m < talk.machines().size(); ++m) {
    const Talk::Machine& machine = talk.machines()[m];
    if (machine.begins < begun_.size()) begun_[machine.begins] = m;
    for (std::uint32_t s = machine.states.first; s < machine.states.first + machine.states.count; ++s) state(s);
  }
  for (std::uint32_t c = 0; c < talk.calls().size(); ++c) {
    if (const auto m = machines.of(talk.calls()[c]); m && of_[c].state != Talk::kNone) callers_[*m].push_back(c);
  }
}

bool TalkBefore::speaks(std::uint32_t call) const {
  const Talk::Call& c = talk_.calls()[call];
  if (c.kind == leads_.says_kind && (c.bank == leads_.says_bank || (leads_.if_bank != 0 && c.bank == leads_.if_bank))) {
    return true;
  }
  const auto machine = machines_.of(c);
  return machine && speaking_[*machine];
}

bool TalkBefore::speaks(const Talk::Range& calls) const {
  for (std::uint32_t i = 0; i < calls.count; ++i) {
    if (speaks(calls.first + i)) return true;
  }
  return false;
}

void TalkBefore::find_who_speaks() {
  speaking_.assign(talk_.machines().size(), false);
  std::vector<std::vector<std::uint32_t>> from(talk_.machines().size());  // of a machine: those that call it
  std::vector<std::uint32_t> next;
  for (std::uint32_t m = 0; m < talk_.machines().size(); ++m) {
    const Talk::Range& its = talk_.machines()[m].states;
    bool says = false;
    const auto look = [&](const Talk::Range& calls) {
      says |= speaks(calls);  // of the machines none is known to yet, and those that it calls are told of behind
      for (std::uint32_t i = 0; i < calls.count; ++i) {
        if (const auto called = machines_.of(talk_.calls()[calls.first + i])) from[*called].push_back(m);
      }
    };
    for (std::uint32_t s = its.first; s < its.first + its.count; ++s) {
      const Talk::State& of = talk_.states()[s];
      look(of.begins), look(of.lasts), look(of.ends);
      each_branch(talk_, of, [&](std::uint32_t b, std::size_t) {
        look(talk_.branches()[b].calls);
        return true;
      });
    }
    if (says) next.push_back(m);
  }
  while (!next.empty()) {
    const std::uint32_t m = next.back();
    next.pop_back();
    if (speaking_[m]) continue;
    speaking_[m] = true;
    next.insert(next.end(), from[m].begin(), from[m].end());
  }
}

void TalkBefore::put(const Talk::Range& calls, Place at, bool said) {
  for (std::uint32_t i = 0; i < calls.count; ++i) {
    at.said = said;
    of_[calls.first + i] = at;
    said = said || speaks(calls.first + i);
  }
}

void TalkBefore::state(std::uint32_t s) {
  const Talk::State& its = talk_.states()[s];
  const TalkWords::Given none;
  TalkWords words(none);  // what they are handed doesn't change what they ask
  const bool begins = speaks(its.begins), lasts = begins || speaks(its.lasts), ends = speaks(its.ends);
  std::vector<Talk::Range> chain;  // what the branches that the last one lies in ask, and it itself
  each_branch(talk_, its, [&](std::uint32_t b, std::size_t deep) {
    const Talk::Branch& branch = talk_.branches()[b];
    const auto from = static_cast<std::uint32_t>(words.held.size());
    static_cast<void>(words.work_out(branch.words));
    const auto end = static_cast<std::uint32_t>(words.held.size());
    if (left_ < end - from + 1) return cut_short_ = true, false;
    left_ -= end - from + 1;
    chain.resize(deep), chain.push_back({from, end - from});
    Place here{s, b, end, {}, end == 0 && lasts};
    for (const Talk::Range& r : chain) {
      if (r.count != 0) here.own.push_back(r);
    }
    put(branch.calls, here, here.said);
    here.said = here.said || ends || speaks(branch.calls);
    if (branch.to < into_.size()) into_[branch.to].push_back(here);
    taken_.push_back(std::move(here));
    return true;
  });
  asks_[s] = std::move(words.held);
  const auto all = static_cast<std::uint32_t>(asks_[s].size());
  put(its.begins, {s, Talk::kNone, 0, {}, false}, false), put(its.lasts, {s, Talk::kNone, 0, {}, false}, begins);
  put(its.ends, {s, Talk::kNone, all, {}, false}, all == 0 && lasts);  // on the way out, whichever branch it is
}

std::span<const TalkHeld> TalkBefore::asks(const Place& p) const {
  if (p.state >= asks_.size()) return {};
  const std::span<const TalkHeld> all(asks_[p.state]);
  return all.first(std::min<std::size_t>(p.end, all.size()));
}

void TalkBefore::each(std::uint32_t call, const std::function<void(const Place&, bool)>& take) {
  if (of_[call].state == Talk::kNone) return;
  std::set<std::pair<std::uint32_t, bool>> seen;  // a state, and whether a line is spoken from its beginning on
  std::vector<std::pair<std::uint32_t, bool>> next;
  const auto from = [&](const Place& p, bool said) {
    if (p.end == 0) {
      next.emplace_back(p.state, said || p.said);
    } else {
      take(p, said || p.said);
    }
  };
  from(of_[call], false);
  while (!next.empty()) {
    const auto [s, said] = next.back();
    next.pop_back();
    if (!seen.emplace(s, said).second) continue;
    if (left_ < into_[s].size() + 1) return void(cut_short_ = true);
    left_ -= into_[s].size() + 1;
    for (const Place& p : into_[s]) from(p, said);
    if (begun_[s] == Talk::kNone) continue;
    for (const std::uint32_t c : callers_[begun_[s]]) {
      if (left_ == 0) return void(cut_short_ = true);
      --left_, from(of_[c], said);
    }
  }
}

}  // namespace en::dk
