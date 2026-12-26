#include "en/dk/next_lines.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <tuple>

#include "en/dk/sha256.hpp"
#include "talk_calls.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

using Given = TalkWords::Given;

class Run {
 public:
  Run(const Talk& talk, const TalkNow& now, const NextLineLimits& limits)
      : talk_(talk), now_(now), limits_(limits), machines_(talk), left_(limits.max_work) {}

  NextLines all() {
    if (const auto first = first_machine()) {
      push(*first, {});
    } else {
      halt(TalkHalt::Over);
    }
    for (bool waited = false; !halted_;) {
      decltype(here_before()) told;
      if (!waited) told = here_before();
      waited = false, later_.reset();
      if (told) {
        // The lines on the way into the state it came back to were said a second time.
        for (std::size_t n = told->lines; n > 0 && out_.lines.size() > told->lines && out_.lines[n - 1] == out_.lines.back(); --n) {
          out_.lines.pop_back();
        }
        const std::set<std::uint32_t> round(entered_.begin() + static_cast<std::ptrdiff_t>(told->entered), entered_.end());
        out_.round.assign(round.begin(), round.end());
        halt(TalkHalt::Round);
        break;
      }
      const std::uint32_t changes = changes_;
      bool moved = false;
      for (std::size_t d = 0; d < out_there_.size() && !moved && !halted_; ++d) moved = look(d);
      if (moved || halted_) continue;
      for (std::size_t d = 0; d < out_there_.size() && !halted_; ++d) {
        if (do_calls(d, talk_.states()[out_there_[d].state].lasts, false) && comes_back(d)) moved = true;
      }
      if (moved || halted_ || changes != changes_) continue;
      if (!later_) return halt(TalkHalt::Waits), finished();
      time_ += *later_ + kMoment, waited = true;
    }
    return finished();
  }

 private:
  using Parts = std::map<std::size_t, double>;  // of the numbers handed, those with a part behind the point
  // A machine that is out, each called by the one before it.
  struct Frame {
    enum class Called : std::uint8_t { None, Out, Back, Ended };  // Ended: it has no way on, and said nothing
    std::uint32_t machine = 0, state = 0;
    Given given;
    Parts parts;
    double since = 0;                  // when it came to its state
    Called called = Called::None;      // what became of the machine that its state called
    std::optional<std::int64_t> with;  // what that came back with, where it is known
    KeptPlaces kept;  // by its words, for those after them: another branch's, a call's, and those of its next states
  };
  enum class Took : std::uint8_t { None, Moved, Halted };

  NextLines finished() {
    if (out_.why == TalkHalt::Choice) out_.offered = std::move(offered_);
    out_.work = limits_.max_work - left_, out_.seconds = time_;
    return std::move(out_);
  }
  void halt(TalkUnclear why) { halt(TalkHalt::Unclear, static_cast<std::int64_t>(why)); }
  // The last words came to something not known.
  void halt(const TalkWords& words) {
    if (words.lacks) return halt(words.lacks->why, words.lacks->asks);
    halt(TalkUnclear::Words);
  }
  void halt(TalkHalt why, std::int64_t asks = 0) {
    if (halted_) return;
    halted_ = true;
    out_.why = why, out_.asks = asks;
    if (!out_there_.empty()) out_.state = out_there_[std::min(at_, out_there_.size() - 1)].state;
    if (why != TalkHalt::Waits && why != TalkHalt::Round) return;
    for (const Frame& f : out_there_) out_.out.push_back(f.state);
  }
  bool spend(std::uint64_t work) {
    if (work > left_) return halt(TalkHalt::TooLong), false;
    left_ -= work;
    return true;
  }

  [[nodiscard]] std::optional<std::uint32_t> first_machine() const {
    const auto& all = talk_.machines();
    std::set<std::uint32_t> called;
    for (const Talk::Call& c : talk_.calls()) {
      if (const auto m = machines_.of(c)) called.insert(*m);
    }
    for (std::uint32_t m = 0; m < all.size(); ++m) {
      if (!called.contains(m) && all[m].states.count != 0) return m;
    }
    return all.empty() || all[0].states.count == 0 ? std::nullopt : std::optional<std::uint32_t>(0);
  }

  struct Been {
    std::size_t lines = 0, entered = 0;  // that it had said by then, and the states it had come to
  };
  // Whether the run has been here before, with the same flags and the same machines out.
  std::optional<Been> here_before() {
    std::vector<std::byte> here;
    const auto put = [&](std::int64_t n) {
      for (int i = 0; i < 8; ++i) here.push_back(static_cast<std::byte>(static_cast<std::uint64_t>(n) >> (8 * i)));
    };
    const auto put_known = [&](const std::optional<std::int64_t>& n) { put(n.has_value()), put(n.value_or(0)); };
    const auto put_real = [&](double n) { put(std::bit_cast<std::int64_t>(n)); };
    const auto put_kept = [&](const Kept& k) {
      put(static_cast<std::int64_t>(k.value.index()) * 2 + k.there);
      if (const auto n = TalkWords::number(k.value)) put(*n);
      if (const auto* part = std::get_if<double>(&k.value)) put_real(*part);
      if (const auto* c = std::get_if<Condition>(&k.value)) put(c->yes.any() * 2 + c->no.any());
      if (const auto* back = std::get_if<CameBack>(&k.value)) {
        put(back->out), put(static_cast<std::int64_t>(back->with.size()));
        for (const auto& [number, ways] : back->with) put(number);
      }
      put(static_cast<std::int64_t>(k.once.size()));
      for (const std::int64_t question : k.once) put(question);
    };
    for (const Frame& f : out_there_) {
      put(f.state), put(static_cast<std::int64_t>(f.called)), put_known(f.with);
      put(static_cast<std::int64_t>(f.given.size()));
      for (const auto& n : f.given) put_known(n);
      for (const auto& [turn, part] : f.parts) put(static_cast<std::int64_t>(turn)), put_real(part);
      for (const Kept& k : f.kept) put_kept(k);
    }
    put(turns_), put(asked_);
    for (const TalkOffer& o : offered_) put(o.answer);
    put(static_cast<std::int64_t>(offered_.size()));
    for (const std::int64_t question : used_) put(question);
    put(static_cast<std::int64_t>(used_.size()));
    for (const auto& [flag, on] : out_.set) put(flag), put(on);
    if (!spend(here.size())) return std::nullopt;
    Sha256 digest;
    digest.add(here);
    const auto [at, first] = been_.emplace(digest.finish(), Been{out_.lines.size(), entered_.size()});
    return first ? std::nullopt : std::optional(at->second);
  }

  // What the words of the machine `d` may ask the game.
  [[nodiscard]] TalkKnown known(std::size_t d) {
    TalkKnown k;
    k.flag = [this](std::uint32_t flag) -> std::optional<bool> {
      if (const auto here = out_.set.find(flag); here != out_.set.end()) return here->second;
      return now_.flag ? now_.flag(flag) : std::nullopt;
    };
    k.other = [this](std::int64_t question) -> TalkKnown::Answer {
      if (turns_ != 0 && now_.choices[choice_].question == question) {
        asked_ = true;
        if (turns_ > now_.chosen.size()) return {std::nullopt, TalkHalt::Choice};
        if (out_.choices < turns_) out_.choices = turns_, out_.since = static_cast<std::uint32_t>(out_.lines.size());
        return {now_.chosen[turns_ - 1]};
      }
      for (const TalkAnswer& a : now_.answers) {
        if (a.question != question) continue;
        out_.answered.insert(question);
        if (a.once && used_.contains(question)) return {std::nullopt, TalkHalt::Again};
        return {a.with, TalkHalt::Asks, a.once};
      }
      return {};
    };
    k.clock = [this, d](std::int64_t question) -> std::optional<Clock> {
      for (const TalkClock& c : now_.clocks) {
        if (c.question == question) return Clock{(time_ - out_there_[d].since) * c.each_second, c.each_second};
      }
      return std::nullopt;
    };
    k.part = [this, d](std::size_t turn) -> std::optional<double> {
      const Parts& parts = out_there_[d].parts;
      const auto at = parts.find(turn);
      return at == parts.end() ? std::nullopt : std::optional(at->second);
    };
    const Frame::Called called = out_there_[d].called;
    if (called == Frame::Called::Out) k.out = true;
    if (called == Frame::Called::Back) k.out = false;
    return k;
  }
  void tell_what_came_back(std::size_t d, TalkWords& words) const {
    const Frame& f = out_there_[d];
    if (f.called == Frame::Called::Out) words.came_back({{}, Ways::none(), true});
    if (f.called == Frame::Called::Back && f.with) words.came_back({{{*f.with, Ways::free()}}, Ways::none(), false});
  }

  void wait_for(const TalkWords& words) {
    for (const double seconds : words.later) later_ = std::min(later_.value_or(seconds), seconds);
  }

  // One look at the branches of the state that the machine `d` is in: whether anything went on.
  bool look(std::size_t d) {
    at_ = d;
    const Talk::State& s = talk_.states()[out_there_[d].state];
    if (s.branches.count == 0) {
      if (out_there_[d].called == Frame::Called::Out) return false;
      over(d, Frame::Called::Ended, std::nullopt);
      return true;
    }
    const TalkKnown k = known(d);
    TalkWords words(out_there_[d].given, &k, &out_there_[d].kept);
    tell_what_came_back(d, words);
    const Took took = take(d, s.branches, words, 0);
    wait_for(words);
    return took == Took::Moved;
  }

  Took take(std::size_t d, const Talk::Range& branches, TalkWords& words, std::uint32_t depth) {
    if (depth > limits_.max_depth) return halt(TalkHalt::TooLong), Took::Halted;
    bool held = false;  // one of them held and led nowhere
    for (std::uint32_t i = 0; i < branches.count; ++i) {
      const Talk::Branch& b = talk_.branches()[talk_.ways_on()[branches.first + i]];
      if (!spend(1 + b.words.size())) return Took::Halted;
      const auto value = words.work_out(b.words);
      if (!value) return halt(TalkHalt::Odd, words.stopped), Took::Halted;
      const Condition c = words.holds(*value);
      if (!c.yes.any()) continue;
      if (c.no.any()) return halt(words), Took::Halted;
      if (held) return halt(TalkUnclear::Held), Took::Halted;  // whether it is looked at then isn't known
      used_.insert(words.once.begin(), words.once.end());
      if (!do_calls(d, b.calls, false)) return Took::Halted;
      if (comes_back(d)) return Took::Moved;
      if (b.within.count != 0) {
        if (const Took within = take(d, b.within, words, depth + 1); within != Took::None) return within;
      }
      if (b.to != Talk::kNone) return lead(d, b.to) ? Took::Moved : Took::Halted;
      held = true;
    }
    return Took::None;
  }

  bool lead(std::size_t d, std::uint32_t to) {
    const Talk::Range& its = talk_.machines()[out_there_[d].machine].states;
    if (to < its.first || to - its.first >= its.count) return halt(TalkUnclear::Astray), false;
    if (++out_.steps > limits_.max_steps) return halt(TalkHalt::TooLong), false;
    if (!do_calls(d, talk_.states()[out_there_[d].state].ends, false)) return false;
    if (comes_back(d)) return true;
    out_there_.resize(d + 1);  // a machine that it called is dropped
    return enter(d, to);
  }

  bool enter(std::size_t d, std::uint32_t state) {
    at_ = d;
    out_there_[d].state = state, out_there_[d].called = Frame::Called::None, out_there_[d].with.reset();
    out_there_[d].since = time_;
    entered_.push_back(state);
    if (!do_calls(d, talk_.states()[state].begins, true)) return false;
    if (comes_back(d)) return true;
    if (!calls_) return true;
    Calls next = *std::exchange(calls_, std::nullopt);
    out_there_[d].called = Frame::Called::Out;
    return push(next.machine, std::move(next.given), std::move(next.parts));
  }

  bool push(std::uint32_t machine, Given given, Parts parts = {}) {
    const Talk::Machine& m = talk_.machines()[machine];
    if (m.states.count == 0) return halt(TalkUnclear::Empty), false;
    if (out_there_.size() >= limits_.max_depth) return halt(TalkHalt::TooLong), false;
    out_there_.push_back({machine, m.begins, std::move(given), std::move(parts), time_, Frame::Called::None, std::nullopt, {}});
    return enter(out_there_.size() - 1, m.begins);
  }

  // The machine `d` is done, and all that it called with it.
  void over(std::size_t d, Frame::Called how, std::optional<std::int64_t> with) {
    if (d == 0) return halt(TalkHalt::Over);
    out_there_.resize(d);
    out_there_.back().called = how, out_there_.back().with = with;
  }
  // Whether the calls just done said what the machine comes back with.
  bool comes_back(std::size_t d) {
    if (!returned_) return false;
    calls_.reset();
    over(d, Frame::Called::Back, *std::exchange(returned_, std::nullopt));
    return true;
  }

  static std::optional<std::int64_t> number(const std::optional<Value>& v) {
    if (!v) return std::nullopt;
    if (const auto n = TalkWords::number(*v)) return n;
    if (const auto* c = std::get_if<Condition>(&*v); c != nullptr && c->yes.any() != c->no.any()) return c->yes.any();
    return std::nullopt;
  }

  bool do_calls(std::size_t d, const Talk::Range& calls, bool may_call) {
    if (calls.count == 0) return true;
    at_ = d;
    const TalkKnown k = known(d);
    for (std::uint32_t i = 0; i < calls.count; ++i) {
      const std::uint32_t which = calls.first + i;
      const Talk::Call& c = talk_.calls()[which];
      std::int32_t bank = c.bank;
      Given numbers;
      Parts parts;
      TalkWords words(out_there_[d].given, &k, &out_there_[d].kept);
      tell_what_came_back(d, words);
      for (std::uint32_t n = 0; n < c.numbers.count; ++n) {
        const auto its = talk_.numbers()[c.numbers.first + n];
        if (!spend(1 + its.size())) return false;
        const auto value = words.work_out(its);
        numbers.push_back(number(value));
        if (const auto* part = value ? std::get_if<double>(&*value) : nullptr) parts.emplace(n, *part);
        wait_for(words);
        if (n == 0 && now_.if_bank != 0 && c.bank == now_.if_bank && is_read(c.kind)) {
          if (!numbers[0]) return halt(words), false;
          if (*numbers[0] == 0) break;
          bank = kTalkDoes, numbers.clear();
        }
      }
      if (!spend(1)) return false;
      if (now_.if_bank != 0 && bank == now_.if_bank && is_read(c.kind)) continue;  // it isn't done
      if (says(bank, c.kind)) {
        if (out_.lines.size() >= limits_.max_lines) return halt(TalkHalt::TooLong), false;
        out_.lines.push_back({which, numbers.empty() ? std::nullopt : numbers.front()});
      } else if (bank == kTalkDoes && c.kind == kTalkSetFlag && numbers.size() == 2) {
        if (!set_flag(numbers)) return halt(TalkUnclear::Flag), false;
      } else if (const auto choice = choice_of(bank, c.kind)) {
        if (!offer(*choice, c.kind, which, numbers)) return false;
      } else if (returns(c)) {
        returned_.emplace(numbers.empty() ? std::nullopt : numbers.front());
      } else if (c.bank == kTalkMachines) {
        const auto machine = machines_.of(c);
        if (!machine) return halt(TalkUnclear::NoMachine), false;
        if (!may_call || calls_) return halt(TalkUnclear::Called), false;
        calls_ = Calls{*machine, std::move(numbers), std::move(parts)};
      } else if (out_.passed.size() < kMostPassed || out_.passed.contains({c.bank, c.kind})) {
        ++out_.passed[{c.bank, c.kind}];
      }
    }
    return true;
  }

  [[nodiscard]] bool says(std::int32_t bank, std::int32_t kind) const {
    return now_.says_bank != 0 && bank == now_.says_bank && kind == now_.says_kind;
  }
  // Which way to choose a call belongs to, in now_.choices.
  [[nodiscard]] std::optional<std::size_t> choice_of(std::int32_t bank, std::int32_t kind) const {
    for (std::size_t c = 0; c < now_.choices.size(); ++c) {
      const TalkChoice& its = now_.choices[c];
      if (its.offers_bank != 0 && bank == its.offers_bank && (kind == its.offers || (its.clears != 0 && kind == its.clears))) {
        return c;
      }
    }
    return std::nullopt;
  }
  // Whether a call of this kind, in the common bank, does something that is read here.
  [[nodiscard]] bool is_read(std::int32_t kind) const {
    return says(kTalkDoes, kind) || kind == kTalkSetFlag || choice_of(kTalkDoes, kind).has_value();
  }

  bool offer(std::size_t choice, std::int32_t kind, std::uint32_t call, const Given& numbers) {
    const TalkChoice& its = now_.choices[choice];
    if (turns_ == 0 || asked_ || choice != choice_) {
      if (kind == its.clears && kind != its.offers) return true;  // what was asked about stands until another list begins
      if (turns_ == 0 || asked_) ++turns_;  // a list that nothing was asked about is no choice of the player's
      asked_ = false, choice_ = choice;
      offered_.clear();
    }
    if (kind != its.offers) return offered_.clear(), true;
    if (!its.always.empty()) {
      offered_.clear();
      for (const std::int64_t answer : its.always) offered_.push_back({answer, call, std::nullopt});
      return true;
    }
    // A list with an answer that can't be told is as far as it goes.
    if (numbers.empty() || !numbers[0]) return halt(TalkUnclear::Offer), false;
    const TalkOffer o{*numbers[0], call, numbers.size() > 1 ? numbers[1] : std::nullopt};
    const auto same = std::find_if(offered_.begin(), offered_.end(), [&](const TalkOffer& x) { return x.answer == o.answer; });
    if (same != offered_.end()) return *same = o, true;
    if (offered_.size() >= kMostOffered) return halt(TalkHalt::TooLong), false;
    offered_.push_back(o);
    return true;
  }

  bool set_flag(const Given& numbers) {
    if (!numbers[0] || !numbers[1] || *numbers[0] <= 0 || *numbers[0] > 0xffff'ffff) return false;
    if (*numbers[1] != 0 && *numbers[1] != 1) return false;
    const auto flag = static_cast<std::uint32_t>(*numbers[0]);
    const bool on = *numbers[1] == 1;
    const auto [at, first] = out_.set.emplace(flag, on);
    if (first || at->second != on) ++changes_;
    at->second = on;
    return true;
  }

  struct Calls {  // of a machine that begins after the calls beside it
    std::uint32_t machine;
    Given given;
    Parts parts;
  };
  static constexpr std::size_t kMostPassed = 256, kMostOffered = 32;
  static constexpr double kMoment = 0.001;  // for what is waited for to be past

  const Talk& talk_;
  const TalkNow& now_;
  const NextLineLimits& limits_;
  const TalkMachines machines_;
  std::uint64_t left_;
  std::deque<Frame> out_there_;  // each stays where it is while others come and go
  std::size_t at_ = 0;  // the machine that is looked at, in out_there_
  std::optional<Calls> calls_;
  double time_ = 0;              // seconds since it began
  std::optional<double> later_;  // until the first that a clock comes to, as this step's words ask it
  std::optional<std::optional<std::int64_t>> returned_;                // what the machine comes back with after them
  std::set<std::int64_t> used_;         // what the player does, and has done
  std::vector<TalkOffer> offered_;      // on the list of the choice that was begun last
  std::uint32_t turns_ = 0;             // choices begun, each once the one before it was asked about
  std::size_t choice_ = 0;              // the last one's, in now_.choices
  bool asked_ = false;                  // what was chosen in it has been asked
  std::map<Sha256::Digest, Been> been_;
  std::vector<std::uint32_t> entered_;  // the states, in order: no more than the steps and the machines called
  std::uint32_t changes_ = 0;
  bool halted_ = false;
  NextLines out_;
};

}  // namespace

NextLines next_lines(const Talk& talk, const TalkNow& now, const NextLineLimits& limits) {
  return Run(talk, now, limits).all();
}

namespace {

// All that the branches of a state ask, whatever they are handed.
void ask_in(const Talk& talk, std::uint32_t state, std::vector<TalkHeld>& into) {
  const Given nothing;
  TalkWords words(nothing);
  std::vector<Talk::Range> lists{talk.states()[state].branches};
  std::set<std::uint32_t> seen;
  while (!lists.empty()) {
    const Talk::Range list = lists.back();
    lists.pop_back();
    for (std::uint32_t i = 0; i < list.count; ++i) {
      const std::uint32_t b = talk.ways_on()[list.first + i];
      if (!seen.insert(b).second) continue;
      static_cast<void>(words.work_out(talk.branches()[b].words));
      if (talk.branches()[b].within.count != 0) lists.push_back(talk.branches()[b].within);
    }
  }
  into.insert(into.end(), words.held.begin(), words.held.end());
}

}  // namespace

std::vector<TalkStay> asked_where_it_stays(const Talk& talk, std::span<const std::uint32_t> out,
                                           std::span<const std::uint32_t> round) {
  std::map<std::tuple<bool, std::int64_t, TalkHow, std::optional<double>>, std::uint32_t> all;
  const auto take = [&](std::uint32_t state, bool calling) {
    std::vector<TalkHeld> held;
    ask_in(talk, state, held);
    for (const TalkHeld& h : held) ++all[{calling, h.question, h.how, h.with}];
  };
  for (std::size_t i = 0; i < out.size(); ++i) take(out[i], i + 1 != out.size());
  for (const std::uint32_t state : round) {
    if (std::find(out.begin(), out.end(), state) == out.end()) take(state, false);
  }
  std::vector<TalkStay> stays;
  for (const auto& [what, times] : all) {
    const auto& [calling, question, how, with] = what;
    stays.push_back({calling, question, how, with, times});
  }
  return stays;
}

NextPassages next_passages(const Talk& talk, const TalkNow& now, const NextLineLimits& limits) {
  NextPassages out;
  out.first = next_lines(talk, now, limits);
  if (out.first.why != TalkHalt::Choice) return out;
  NextLineLimits left = limits;
  left.max_work -= std::min(left.max_work, out.first.work);
  TalkNow then = now;
  // Its own choice is the first without an answer: one more is all that it takes.
  then.chosen.push_back(0);
  for (const TalkOffer& o : out.first.offered) {
    then.chosen.back() = o.answer;
    NextPassages::Behind b{o, next_lines(talk, then, left), static_cast<std::uint32_t>(out.first.lines.size())};
    // A line whose number is reckoned from the answer was come to without one before: it belongs behind it.
    if (b.then.choices == then.chosen.size()) b.from = b.then.since;
    left.max_work -= std::min(left.max_work, b.then.work);
    out.behind.push_back(std::move(b));
  }
  return out;
}

}  // namespace en::dk
