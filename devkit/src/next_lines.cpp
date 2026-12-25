#include "en/dk/next_lines.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <span>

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
    while (!halted_) {
      if (const auto told = here_before()) {
        // The lines on the way into the state it came back to were said a second time.
        for (std::size_t n = *told; n > 0 && out_.lines.size() > *told && out_.lines[n - 1] == out_.lines.back(); --n) {
          out_.lines.pop_back();
        }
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
      if (!moved && changes == changes_) halt(TalkHalt::Waits);
    }
    return std::move(out_);
  }

 private:
  // A machine that is out, each called by the one before it.
  struct Frame {
    enum class Called : std::uint8_t { None, Out, Back, Ended };  // Ended: it has no way on, and said nothing
    std::uint32_t machine = 0, state = 0;
    Given given;
    Called called = Called::None;      // what became of the machine that its state called
    std::optional<std::int64_t> with;  // what that came back with, where it is known
  };
  struct Open {  // what words asked that there is no answer to
    TalkHalt why;
    std::int64_t asks;
  };
  enum class Took : std::uint8_t { None, Moved, Halted };

  void halt(TalkHalt why, std::int64_t asks = 0) {
    if (halted_) return;
    halted_ = true;
    out_.why = why, out_.asks = asks;
    if (!out_there_.empty()) out_.state = out_there_[std::min(at_, out_there_.size() - 1)].state;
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

  // Whether the run has been here before, with the same flags and the same machines out: how many lines it had by then.
  std::optional<std::size_t> here_before() {
    std::vector<std::byte> here;
    const auto put = [&](std::int64_t n) {
      for (int i = 0; i < 8; ++i) here.push_back(static_cast<std::byte>(static_cast<std::uint64_t>(n) >> (8 * i)));
    };
    const auto put_known = [&](const std::optional<std::int64_t>& n) { put(n.has_value()), put(n.value_or(0)); };
    for (const Frame& f : out_there_) {
      put(f.state), put(static_cast<std::int64_t>(f.called)), put_known(f.with);
      put(static_cast<std::int64_t>(f.given.size()));
      for (const auto& n : f.given) put_known(n);
    }
    for (const std::int64_t question : used_) put(question);
    put(static_cast<std::int64_t>(used_.size()));
    for (const auto& [flag, on] : out_.set) put(flag), put(on);
    if (!spend(here.size())) return std::nullopt;
    Sha256 digest;
    digest.add(here);
    const auto [at, first] = been_.emplace(digest.finish(), out_.lines.size());
    return first ? std::nullopt : std::optional(at->second);
  }

  // What the words of the machine `d` may ask the game.
  [[nodiscard]] TalkKnown known(std::size_t d) {
    TalkKnown k;
    k.flag = [this](std::uint32_t flag) -> std::optional<bool> {
      if (const auto here = out_.set.find(flag); here != out_.set.end()) return here->second;
      const auto set = now_.flag ? now_.flag(flag) : std::nullopt;
      if (!set) open_ = {TalkHalt::Flag, flag};
      return set;
    };
    k.other = [this](std::int64_t question) -> std::optional<std::int64_t> {
      for (const TalkAnswer& a : now_.answers) {
        if (a.question != question) continue;
        if (!a.once) return a.with;
        if (used_.contains(question)) return open_ = {TalkHalt::Again, question}, std::nullopt;
        once_.insert(question);
        return a.with;
      }
      open_ = {TalkHalt::Asks, question};
      return std::nullopt;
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
    TalkWords words(out_there_[d].given, &k);
    tell_what_came_back(d, words);
    open_.reset(), once_.clear();
    return take(d, s.branches, words, 0) == Took::Moved;
  }

  Took take(std::size_t d, const Talk::Range& branches, TalkWords& words, std::uint32_t depth) {
    if (depth > limits_.max_depth) return halt(TalkHalt::TooLong), Took::Halted;
    bool held = false;  // one of them held and led nowhere
    for (std::uint32_t i = 0; i < branches.count; ++i) {
      const Talk::Branch& b = talk_.branches()[talk_.ways_on()[branches.first + i]];
      if (!spend(1 + b.words.size())) return Took::Halted;
      const auto open = std::exchange(open_, std::nullopt);
      const auto once = std::exchange(once_, {});
      words.fetched = false;
      const auto value = words.work_out(b.words);
      if (words.fetched) {  // and with a value that words before these asked for
        if (!open_) open_ = open;
        once_.insert(once.begin(), once.end());
      }
      if (!value) return halt(TalkHalt::Odd), Took::Halted;
      const Condition c = TalkWords::so(*value);
      if (!c.yes.any()) {
        if (!open_) open_ = open;
        once_.insert(once.begin(), once.end());
        continue;
      }
      if (c.no.any()) return halt(open_ ? open_->why : TalkHalt::Unclear, open_ ? open_->asks : 0), Took::Halted;
      if (held) return halt(TalkHalt::Unclear), Took::Halted;  // whether it is looked at then isn't known
      used_.insert(once_.begin(), once_.end());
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
    if (to < its.first || to - its.first >= its.count) return halt(TalkHalt::Unclear), false;
    if (++out_.steps > limits_.max_steps) return halt(TalkHalt::TooLong), false;
    if (!do_calls(d, talk_.states()[out_there_[d].state].ends, false)) return false;
    if (comes_back(d)) return true;
    out_there_.resize(d + 1);  // a machine that it called is dropped
    return enter(d, to);
  }

  bool enter(std::size_t d, std::uint32_t state) {
    at_ = d;
    out_there_[d].state = state, out_there_[d].called = Frame::Called::None, out_there_[d].with.reset();
    if (!do_calls(d, talk_.states()[state].begins, true)) return false;
    if (comes_back(d)) return true;
    if (!calls_) return true;
    const auto [machine, given] = *std::exchange(calls_, std::nullopt);
    out_there_[d].called = Frame::Called::Out;
    return push(machine, given);
  }

  bool push(std::uint32_t machine, Given given) {
    const Talk::Machine& m = talk_.machines()[machine];
    if (m.states.count == 0) return halt(TalkHalt::Unclear), false;
    if (out_there_.size() >= limits_.max_depth) return halt(TalkHalt::TooLong), false;
    out_there_.push_back({machine, m.begins, std::move(given), Frame::Called::None, std::nullopt});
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
      Given numbers;
      TalkWords words(out_there_[d].given, &k);
      tell_what_came_back(d, words);
      for (std::uint32_t n = 0; n < c.numbers.count; ++n) {
        const auto its = talk_.numbers()[c.numbers.first + n];
        if (!spend(1 + its.size())) return false;
        numbers.push_back(number(words.work_out(its)));
      }
      if (!spend(1)) return false;
      if (now_.says_bank != 0 && c.bank == now_.says_bank && c.kind == now_.says_kind) {
        if (out_.lines.size() >= limits_.max_lines) return halt(TalkHalt::TooLong), false;
        out_.lines.push_back({which, numbers.empty() ? std::nullopt : numbers.front()});
      } else if (sets_flag(c)) {
        if (!set_flag(numbers)) return halt(TalkHalt::Unclear), false;
      } else if (returns(c)) {
        returned_.emplace(numbers.empty() ? std::nullopt : numbers.front());
      } else if (c.bank == kTalkMachines) {
        const auto machine = machines_.of(c);
        if (!machine || !may_call || calls_) return halt(TalkHalt::Unclear), false;
        calls_.emplace(*machine, std::move(numbers));
      } else if (out_.passed.size() < kMostPassed || out_.passed.contains({c.bank, c.kind})) {
        ++out_.passed[{c.bank, c.kind}];
      }
    }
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

  static constexpr std::size_t kMostPassed = 256;

  const Talk& talk_;
  const TalkNow& now_;
  const NextLineLimits& limits_;
  const TalkMachines machines_;
  std::uint64_t left_;
  std::vector<Frame> out_there_;
  std::size_t at_ = 0;  // the machine that is looked at, in out_there_
  std::optional<std::pair<std::uint32_t, Given>> calls_;               // a machine that begins after these calls
  std::optional<std::optional<std::int64_t>> returned_;                // what the machine comes back with after them
  std::optional<Open> open_;
  std::set<std::int64_t> once_, used_;  // what the player does: asked by these words, and done
  std::map<Sha256::Digest, std::size_t> been_;
  std::uint32_t changes_ = 0;
  bool halted_ = false;
  NextLines out_;
};

}  // namespace

NextLines next_lines(const Talk& talk, const TalkNow& now, const NextLineLimits& limits) {
  return Run(talk, now, limits).all();
}

}  // namespace en::dk
