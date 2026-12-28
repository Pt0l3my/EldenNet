#include "talk_near.hpp"

#include <algorithm>
#include <deque>

namespace en::dk {
namespace {

// How somebody fares: near or gone off, dead, struck, their health, why a talk is broken off.
bool is_fare(std::int64_t question) {
  return question == 1 || question == 3 || question == 5 || question == 6 || question == 12;
}

}  // namespace

TalkMap::TalkMap(const Talk& talk, const TalkNow& leads, std::span<const std::pair<std::uint32_t, bool>> fixed, Shut shut)
    : talk_(talk), leads_(leads), machines_(talk), shut_(shut), machine_of_(talk.states().size(), 0) {
  known_.flag = [fixed, shut](std::uint32_t flag) -> std::optional<bool> {
    for (const auto& [which, on] : fixed) {
      if (which == flag && shut == Shut::Both) return on;
    }
    return std::nullopt;
  };
  known_.other = [this, shut](std::int64_t question, std::span<const std::int64_t> given) -> TalkKnown::Answer {
    if (question == leads_.parts.there && question != 0 && shut != Shut::None && given.size() == 1 && given[0] != 0) {
      return {machines_.numbered(given[0]).has_value()};  // whatever happens
    }
    if (shut >= Shut::Never || !is_fare(question)) return {};
    for (const TalkAnswer& a : leads_.answers) {
      if (a.question == question) return {a.with, TalkHalt::Asks};
    }
    return {};
  };
  known_.open = [](const TalkKnown::Open&) { return Condition{}; };
  for (std::uint32_t m = 0; m < talk.machines().size(); ++m) {
    const Talk::Range& its = talk.machines()[m].states;
    for (std::uint32_t s = 0; s < its.count; ++s) machine_of_[its.first + s] = m;
  }
  if (const auto first = first_machine(talk, machines_)) with(*first, {});
  for (std::size_t h = 0; h < handed_.size() && left_ != 0; ++h) read(Handed(handed_[h]));  // which may find more of them
  measure();
}

std::uint32_t TalkMap::with(std::uint32_t machine, const Given& given) {
  const Talk::Machine& m = talk_.machines()[machine];
  if (m.states.count == 0) return kNone;
  if (const auto at = all_.find({machine, given}); at != all_.end()) return handed_[at->second].first + (m.begins - m.states.first);
  if (nodes_.size() + m.states.count > kMostNodes) return cut_short_ = true, kNone;
  const auto first = static_cast<std::uint32_t>(nodes_.size());
  all_.emplace(std::pair(machine, given), static_cast<std::uint32_t>(handed_.size()));
  handed_.push_back({machine, first, given});
  nodes_.resize(nodes_.size() + m.states.count);
  return first + (m.begins - m.states.first);
}

bool TalkMap::spend(std::size_t bytes) {
  if (bytes >= left_ || ways_ >= kMostWays) return cut_short_ = true, false;
  left_ -= bytes + 1;
  return true;
}

bool TalkMap::says(const Talk::Range& calls) const {
  for (std::uint32_t i = 0; i < calls.count; ++i) {
    const Talk::Call& c = talk_.calls()[calls.first + i];
    if (c.kind == leads_.says_kind && (c.bank == leads_.says_bank || (leads_.if_bank != 0 && c.bank == leads_.if_bank))) return true;
  }
  return false;
}

void TalkMap::parts(const Talk::Range& calls, TalkWords& words, const std::vector<std::uint32_t>& within, Node& into) {
  for (std::uint32_t i = 0; i < calls.count; ++i) {
    const Talk::Call& c = talk_.calls()[calls.first + i];
    if (leads_.parts.begins == 0 || c.bank != kTalkDoes || c.kind != leads_.parts.begins || c.numbers.count != 1) continue;
    const auto its_words = talk_.numbers()[c.numbers.first];
    if (!spend(its_words.size())) return;
    const auto value = words.work_out(its_words);
    const auto number = value ? TalkWords::number(*value) : std::nullopt;
    const auto machine = number ? machines_.numbered(*number) : std::nullopt;
    if (!machine) continue;
    if (const std::uint32_t to = with(*machine, {}); to != kNone) into.ways.push_back({to, within}), ++ways_;
  }
}

void TalkMap::read(const Handed& of) {
  const Talk::Range& its = talk_.machines()[of.machine].states;
  for (std::uint32_t s = 0; s < its.count; ++s) {
    const Talk::State& state = talk_.states()[its.first + s];
    Node node;
    TalkWords words(of.given, &known_);
    if (says(state.begins) || says(state.lasts) || says(state.ends)) node.steps = 0;
    for (std::uint32_t i = 0; i < state.begins.count; ++i) {
      const Talk::Call& c = talk_.calls()[state.begins.first + i];
      const auto machine = machines_.of(c);
      if (!machine) continue;
      Given given;
      for (std::uint32_t n = 0; n < c.numbers.count; ++n) {
        const auto its_words = talk_.numbers()[c.numbers.first + n];
        if (!spend(its_words.size())) return;
        const auto value = words.work_out(its_words);
        given.push_back(value ? TalkWords::number(*value) : std::nullopt);
      }
      if (const std::uint32_t to = with(*machine, given); to != kNone) node.ways.push_back({to, {}}), ++ways_;
      words.came_back(CameBack{{}, Ways::free(), CameBack::Is::Either});
    }
    std::vector<std::uint32_t> within;
    parts(state.begins, words, within, node);
    branches(of, state.branches, words, within, node);
    nodes_[of.first + s] = std::move(node);
  }
}

void TalkMap::branches(const Handed& of, const Talk::Range& list, TalkWords& words, std::vector<std::uint32_t>& within, Node& into) {
  if (within.size() >= kMostWithin) return;
  const Talk::Range& its = talk_.machines()[of.machine].states;
  for (std::uint32_t i = 0; i < list.count; ++i) {
    const std::uint32_t which = talk_.ways_on()[list.first + i];
    const Talk::Branch& b = talk_.branches()[which];
    if (!spend(b.words.size() + b.calls.count)) return;
    const auto value = words.work_out(b.words);
    if (!value && shut_ != Shut::None) return;  // a run halts there
    const Condition so = shut_ == Shut::None ? Condition{} : words.holds(*value);
    if (so.yes.any()) {
      within.push_back(which);
      if (says(b.calls)) into.ways.push_back({kNone, within}), ++ways_;
      parts(b.calls, words, within, into);
      if (b.to != Talk::kNone && b.to >= its.first && b.to - its.first < its.count) {
        into.ways.push_back({of.first + (b.to - its.first), within}), ++ways_;
      }
      branches(of, b.within, words, within, into);
      within.pop_back();
    }
    if (!so.no.any() && b.to != Talk::kNone) return;  // it always holds: none behind it is ever looked at
  }
}

void TalkMap::measure() {
  std::vector<std::vector<std::uint32_t>> from(nodes_.size());
  std::deque<std::uint32_t> next;
  for (std::uint32_t n = 0; n < nodes_.size(); ++n) {
    bool on_the_way = false;
    for (const Way& w : nodes_[n].ways) {
      if (w.to == kNone) on_the_way = true;
      else from[w.to].push_back(n);
    }
    if (nodes_[n].steps == 0) next.push_front(n);
    else if (on_the_way) nodes_[n].steps = 1, next.push_back(n);
  }
  while (!next.empty()) {
    const std::uint32_t n = next.front();
    next.pop_front();
    for (const std::uint32_t f : from[n]) {
      if (nodes_[f].steps <= nodes_[n].steps + 1) continue;
      nodes_[f].steps = nodes_[n].steps + 1;
      next.push_back(f);
    }
  }
}

// A number that isn't known on the map may be any: of the machines that fit so, the nearest.
const TalkMap::Node* TalkMap::find(const TalkPlace& at) const {
  if (at.state >= machine_of_.size() || talk_.machines().empty()) return nullptr;
  const std::uint32_t machine = machine_of_[at.state], turn = at.state - talk_.machines()[machine].states.first;
  if (const auto same = all_.find({machine, at.given}); same != all_.end()) return &nodes_[handed_[same->second].first + turn];
  const Node* best = nullptr;
  std::size_t tried = 0;
  for (auto h = all_.lower_bound({machine, Given{}}); h != all_.end() && h->first.first == machine && ++tried <= kMostFits; ++h) {
    const Given& given = h->first.second;
    bool fits = given.size() == at.given.size();
    for (std::size_t i = 0; fits && i < given.size(); ++i) fits = !given[i] || given[i] == at.given[i];
    const Node* its = &nodes_[handed_[h->second].first + turn];
    if (fits && (best == nullptr || its->steps < best->steps)) best = its;
  }
  return best;
}

std::uint32_t TalkMap::steps(const TalkPlace& at) const {
  const Node* n = find(at);
  return n == nullptr ? kNone : n->steps;
}

std::vector<std::vector<std::uint32_t>> TalkMap::nearer(const TalkPlace& at) const {
  std::vector<std::vector<std::uint32_t>> out;
  const Node* n = find(at);
  if (n == nullptr || n->steps == kNone) return out;
  for (const Way& w : n->ways) {
    if (w.branches.empty()) continue;
    if ((w.to == kNone ? 0 : nodes_[w.to].steps) < n->steps) out.push_back(w.branches);
  }
  return out;
}

std::vector<TalkHeld> asked_by(const Talk& talk, const TalkPlace& at, std::uint32_t branch) {
  TalkWords words(at.given);
  words.tells_called = true;
  words.came_back(CameBack{{}, Ways::free(), CameBack::Is::Either});
  // The branches of its state in their turn, for what the words of one keep for another.
  std::vector<Talk::Range> lists{talk.states()[at.state].branches};
  for (std::size_t looked = 0; !lists.empty() && looked < 100'000;) {
    const Talk::Range list = lists.back();
    lists.pop_back();
    for (std::uint32_t i = 0; i < list.count; ++i, ++looked) {
      const std::uint32_t b = talk.ways_on()[list.first + i];
      const std::size_t before = words.held.size();
      static_cast<void>(words.work_out(talk.branches()[b].words));
      if (b == branch) return {words.held.begin() + static_cast<std::ptrdiff_t>(std::min(before, words.held.size())), words.held.end()};
      if (talk.branches()[b].within.count != 0) lists.push_back(talk.branches()[b].within);
    }
  }
  return {};
}

}  // namespace en::dk
