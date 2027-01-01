#include "en/dk/talk_choices.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <span>
#include <tuple>
#include <variant>

#include "talk_calls.hpp"
#include "talk_order.hpp"
#include "talk_words.hpp"

namespace en::dk {
namespace {

using Given = TalkWords::Given;
using Leads = TalkChoices::Leads;

// What isn't known and is no flag stands in the ways as a flag of its own: no script's number is as high.
constexpr std::uint32_t kOpenFrom = 0xf000'0000;
constexpr std::size_t kMostOpen = 100'000;
constexpr int kMostRounds = 3;  // of a machine, where a way back finds something new
constexpr std::int64_t kAny = -1;  // of the parts that were over
constexpr std::uint32_t kStart = 0xffff'ffff;  // instead of a list: from the talk's beginning, or a machine's

bool nothing_asked(const Ways& w) { return w.each().size() == 1 && w.each()[0].empty() && !w.vague(); }

// An answer of a list.
struct Pick {
  std::uint32_t list = kStart;
  std::int64_t answer = 0;
  friend auto operator<=>(const Pick&, const Pick&) = default;
};

bool same(const Kept& a, const Kept& b) {
  if (!a.there || !b.there || a.value.index() != b.value.index()) return false;
  if (const auto* n = std::get_if<std::int64_t>(&a.value)) return *n == std::get<std::int64_t>(b.value);
  if (const auto* n = std::get_if<double>(&a.value)) return *n == std::get<double>(b.value);
  return false;
}

class Walk {
 public:
  Walk(const Talk& talk, const TalkNow& now, const TalkChoiceLimits& limits)
      : talk_(talk), now_(now), limits_(limits), machines_(talk), left_(limits.max_work) {}

  TalkChoices all() {
    const auto first = first_machine(talk_, machines_);
    if (!first) return {};
    look_over();
    Here here;
    here.ways = Ways::free(), here.behind = {Pick{}};
    for (auto& [with, end] : go_through({*first, {}, {}}, std::move(here), 0).exits) happens(end, end.ways, kNothing, true);
    return told();
  }

 private:
  // Where a machine is, by all the ways that led there.
  struct Here {
    Ways ways = Ways::none();
    std::set<std::uint32_t> up;  // the lists that the question of what was chosen may be about
    std::set<std::uint32_t> to;  // the lists that a row goes to; none once that question was asked
    std::set<Pick> picked;       // what it was answered with, until the next list
    std::set<Pick> behind;       // the last choices before this
    std::set<Pick> fresh;        // of them, those since which nothing has happened
    std::int64_t over = 0;       // the part that was over last (TalkParts), 0 for none; kAny where the ways here differ
    KeptPlaces kept;
  };
  // What a choice came to first, a bit each; and beside those, that something was asked of the game before.
  static constexpr std::uint8_t kLines = 1, kList = 2, kCalls = 4, kNothing = 8, kBeside = 16;
  struct Led {
    std::uint8_t may = 0, sure = 0;
  };
  struct Gone {  // a machine gone through
    std::map<std::optional<std::int64_t>, Here> exits;  // by what it came back with
    std::set<std::uint32_t> lists;                      // put up in it
    Led led;  // of an idle one, what it did first
  };
  struct Machine {  // one being gone through
    std::uint32_t which;
    const Given& given;
    const Given& fixed;  // of these, the ones that the script itself has: they hang on no flag and no answer
    std::uint32_t depth;
    Gone& gone;
    std::map<std::uint32_t, Here> at;
    std::map<std::uint32_t, Here> again;  // reached by a way back: for the first time, or with a list up not asked about yet
    std::map<std::uint32_t, Here> after;  // likewise, with a choice since which nothing has happened
    std::set<std::uint32_t> been;
  };
  struct Called {
    std::uint32_t machine = 0;
    Given given, fixed;
  };
  // One way that a state may be found in: with the machine that it called still out, or back with this; and with nothing
  // chosen, or this.
  struct Case {
    Here here;
    std::optional<bool> out;
    bool came = false;
    std::optional<std::int64_t> with;
    std::optional<std::int64_t> begun;  // a part, by the state's own calls
    std::optional<Pick> chosen;
    KeptPlaces kept;
    bool asked = false;              // its words have asked what was chosen
    std::vector<std::uint8_t> went;  // of each branch looked at, whether it may hold, and may not
    const std::vector<std::uint8_t>* undecided = nullptr;  // `went` with nothing chosen
    bool picked = false;                                   // `here` is behind that choice already
  };
  struct Row {
    std::int64_t answer;
    std::optional<std::int64_t> text;
    Ways ways;
  };
  struct List {
    std::size_t choice = 0;
    std::set<Pick> behind;
    std::optional<std::int64_t> says;
    std::uint32_t mark = 0;
    std::vector<Row> rows;
    std::map<std::tuple<std::int64_t, std::int32_t, std::int64_t, std::int64_t>, Ways> opens;  // the answer first
  };

  bool spend(std::uint64_t work) {
    if (work > left_) return out_.cut_short = true, left_ = 0, false;
    left_ -= work;
    return true;
  }
  static std::uint64_t size(const Ways& w) {
    std::uint64_t n = 1;
    for (const Ways::Way& way : w.each()) n += 1 + way.size();
    return n;
  }
  Ways both(const Ways& a, const Ways& b) {
    if (!a.any() || !b.any()) return Ways::none();
    return spend(size(a) * b.each().size() + size(b) * a.each().size()) ? a.after(b) : Ways::none();
  }
  void join(Ways& a, const Ways& b) {
    if (nothing_asked(a) || nothing_asked(b)) {
      a = Ways::free();
    } else if (spend(size(a) + size(b))) {
      a.join(b);
    }
  }
  void join(Here& a, const Here& b) {
    if (!b.ways.any() || !spend(1 + b.up.size() + b.to.size() + b.picked.size() + b.behind.size() + b.fresh.size())) return;
    if (!a.ways.any()) {
      a = b;
      return;
    }
    join(a.ways, b.ways);
    a.up.insert(b.up.begin(), b.up.end()), a.to.insert(b.to.begin(), b.to.end());
    a.picked.insert(b.picked.begin(), b.picked.end()), a.behind.insert(b.behind.begin(), b.behind.end());
    a.fresh.insert(b.fresh.begin(), b.fresh.end());
    if (a.over != b.over) a.over = kAny;
    for (std::size_t i = 0; i < a.kept.size(); ++i) {
      if (!same(a.kept[i], b.kept[i])) a.kept[i] = {};
    }
  }

  [[nodiscard]] std::int64_t question(std::uint32_t list) const { return now_.choices[lists_[list].choice].question; }
  [[nodiscard]] bool chooses(std::int64_t question) const {
    return std::any_of(now_.choices.begin(), now_.choices.end(), [&](const TalkChoice& c) { return c.question == question; });
  }
  [[nodiscard]] std::optional<std::size_t> choice_of(std::int32_t kind) const {
    for (std::size_t c = 0; c < now_.choices.size(); ++c) {
      const TalkChoice& its = now_.choices[c];
      if (its.offers_bank == kTalkDoes && (kind == its.offers || (its.clears != 0 && kind == its.clears))) return c;
    }
    return std::nullopt;
  }
  [[nodiscard]] bool begins(const Talk::Call& c) const {
    return now_.parts.begins != 0 && does(c) && c.kind == now_.parts.begins;
  }
  [[nodiscard]] bool opens(std::int32_t kind) const {
    return std::find(now_.opens.begin(), now_.opens.end(), kind) != now_.opens.end();
  }
  // The common bank's calls, also by the bank that asks first.
  [[nodiscard]] bool does(const Talk::Call& c) const {
    return c.bank == kTalkDoes || (now_.if_bank != 0 && c.bank == now_.if_bank);
  }

  // Which machines have nothing to do with choices, called ones included: what they come back with is worked out once.
  // And which questions of what was chosen each state's branches ask.
  void look_over() {
    const std::size_t count = talk_.machines().size();
    order_.resize(count), idle_.assign(count, true), stands_.assign(talk_.calls().size(), 0);
    std::vector<std::set<std::uint32_t>> calls(count);
    for (std::uint32_t m = 0; m < count; ++m) {
      order_[m] = order_of(talk_, m, limits_.max_depth, [this](std::uint64_t work) { return spend(work); }, out_.cut_short);
      for (const std::uint32_t s : order_[m].states) {
        const Talk::State& state = talk_.states()[s];
        for (const Talk::Range& range : {state.begins, state.lasts, state.ends}) look_over(m, s, range, calls[m]);
        std::vector<Talk::Range> lists{state.branches};
        while (!lists.empty()) {
          const Talk::Range list = lists.back();
          lists.pop_back();
          if (!spend(1 + list.count)) return;
          for (std::uint32_t i = 0; i < list.count; ++i) {
            const Talk::Branch& b = talk_.branches()[talk_.ways_on()[list.first + i]];
            look_over(m, s, b.calls, calls[m]);
            const auto asked = asks_choice(b.words);
            if (!asked.empty()) idle_[m] = false, asks_[s].insert(asked.begin(), asked.end());
            if (b.within.count != 0) lists.push_back(b.within);
          }
        }
      }
    }
    for (bool changed = true; changed;) {
      changed = false;
      for (std::uint32_t m = 0; m < count; ++m) {
        if (!idle_[m] || std::all_of(calls[m].begin(), calls[m].end(), [&](std::uint32_t c) { return idle_[c]; })) continue;
        idle_[m] = false, changed = true;
      }
    }
  }
  void look_over(std::uint32_t machine, std::uint32_t state, const Talk::Range& range, std::set<std::uint32_t>& calls) {
    for (std::uint32_t i = 0; i < range.count; ++i) {
      stands_[range.first + i] = state - talk_.machines()[machine].states.first;
      const Talk::Call& c = talk_.calls()[range.first + i];
      if (does(c) && (choice_of(c.kind) || opens(c.kind))) idle_[machine] = false;
      if (c.bank == kTalkMachines) {
        if (const auto called = machines_.of(c)) calls.insert(*called);
      }
      for (std::uint32_t m = 0; begins(c) && m < talk_.machines().size(); ++m) calls.insert(m);  // which one, its caller may say
      for (std::uint32_t n = 0; n < c.numbers.count; ++n) {
        if (!asks_choice(talk_.numbers()[c.numbers.first + n]).empty()) idle_[machine] = false;
      }
    }
  }
  std::set<std::int64_t> asks_choice(std::span<const std::byte> bytes) {
    std::set<std::int64_t> out;
    if (!spend(1 + bytes.size())) return out;
    const Given nothing;
    TalkWords words(nothing);
    static_cast<void>(words.work_out(bytes));
    for (const auto& [asked, numbers] : words.questions) {
      if (chooses(asked)) out.insert(asked);
    }
    return out;
  }

  // What stands for something not known. Two that can't both be so, or neither, are one and its opposite: then what hangs
  // on neither of them is known to.
  Condition open(const TalkKnown::Open& o) {
    if (o.question != 0 && std::find(now_.passing.begin(), now_.passing.end(), o.question) != now_.passing.end()) return {};
    enum Against : std::int64_t { So, Same, AtLeast, Else };
    std::int64_t against = Else, number = 0;
    std::uint64_t given = o.given;
    bool yes = true;
    const double with = o.with.value_or(0.5);
    const bool whole = with == std::floor(with) && std::abs(with) < 1e15;
    if (o.question != 0 && (whole || o.how == TalkHow::Bare)) {
      number = o.how == TalkHow::Bare ? 0 : static_cast<std::int64_t>(with);
      switch (o.how) {
        case TalkHow::Bare: against = So; break;
        case TalkHow::Same: against = Same; break;
        case TalkHow::NotSame: against = Same, yes = false; break;
        case TalkHow::AtLeast: against = AtLeast; break;
        case TalkHow::Below: against = AtLeast, yes = false; break;
        case TalkHow::Above: against = AtLeast, ++number; break;
        case TalkHow::AtMost: against = AtLeast, ++number, yes = false; break;
        case TalkHow::Otherwise: break;
      }
      if (against == Same && number == 0) against = So, yes = !yes;
      if (against == Same && number == 1) against = So, number = 0;  // most of what is asked is answered with 0 or 1
      if (against == AtLeast && number == 1) against = So, number = 0;
    }
    if (against == Else) given = word_, number = ordinal_++;
    const auto [at, fresh] = open_.try_emplace({o.question, given, against, number}, static_cast<std::uint32_t>(open_.size()));
    if (fresh) {
      if (open_.size() > kMostOpen) return open_.erase(at), out_.cut_short = true, Condition{};
      opened_.push_back(o.question);
    }
    return Condition::of(kOpenFrom + at->second, yes);
  }

  TalkKnown known(Case& c) {
    TalkKnown k;
    k.flag = [this](std::uint32_t flag) {
      const auto set = now_.flag ? now_.flag(flag) : std::nullopt;
      if (!set) out_.needs.insert(flag);
      return set;
    };
    k.other = [this, &c](std::int64_t asked, std::span<const std::int64_t> given) -> TalkKnown::Answer {
      for (const TalkAnswer& a : now_.answers) {
        if (a.question == asked) return {a.with, TalkHalt::Asks, false};
      }
      if (now_.parts.there != 0 && asked == now_.parts.there && given.size() == 1 && given[0] != 0) {
        return {machines_.numbered(given[0]).has_value(), TalkHalt::Asks, false};
      }
      if (now_.parts.last != 0 && asked == now_.parts.last && c.here.over != kAny) return {c.here.over, TalkHalt::Asks, false};
      if (!chooses(asked)) return {};
      c.asked = true;
      if (c.chosen) return {question(c.chosen->list) == asked ? c.chosen->answer : 0, TalkHalt::Asks, false};
      std::set<std::int64_t> picked;
      for (const Pick& p : c.here.picked) {
        if (question(p.list) == asked) picked.insert(p.answer);
      }
      if (picked.size() > 1) return {};
      return {picked.empty() ? 0 : *picked.begin(), TalkHalt::Asks, false};
    };
    k.open = [this](const TalkKnown::Open& o) { return open(o); };
    return k;
  }

  Condition said(TalkWords& words, std::span<const std::byte> bytes) {
    word_ = static_cast<std::uint64_t>(std::bit_cast<std::uintptr_t>(bytes.data())), ordinal_ = 0;
    const auto value = words.work_out(bytes);
    return value ? words.holds(*value) : open({});
  }
  std::optional<std::int64_t> number(TalkWords& words, std::span<const std::byte> bytes) {
    word_ = static_cast<std::uint64_t>(std::bit_cast<std::uintptr_t>(bytes.data())), ordinal_ = 0;
    const auto value = words.work_out(bytes);
    if (!value) return std::nullopt;
    if (const auto n = TalkWords::number(*value)) return n;
    if (const auto* c = std::get_if<Condition>(&*value); c != nullptr && c->yes.any() != c->no.any()) return c->yes.any();
    return std::nullopt;
  }

  Gone go_through(const Called& called, Here here, std::uint32_t depth) {
    const auto& [machine, given, fixed] = called;
    if (depth > limits_.max_depth || !going_.insert({machine, given}).second) return out_.cut_short = true, Gone{};
    Gone gone;
    const TalkOrder& order = order_[machine];
    Machine m{machine, given, fixed, depth, gone, {}, {}, {}, {}};
    here.kept = {};
    if (!order.states.empty()) m.again[order.states.front()] = std::move(here);
    const auto once = [&] {
      for (const std::uint32_t state : order.states) {
        Here there = std::move(m.at[state]);
        if (there.ways.any() && spend(1)) m.been.insert(state), go_on(m, state, std::move(there));
      }
    };
    for (int round = 0; round < kMostRounds && !m.again.empty(); ++round) m.at = std::exchange(m.again, {}), once();
    if (!m.after.empty()) {
      const bool before = std::exchange(only_after_, true);
      m.at = std::exchange(m.after, {}), once();
      only_after_ = before;
    }
    going_.erase({machine, given});
    return gone;
  }
  // The same, of a machine called from `here`. An idle one is gone through once for all, from nowhere.
  Gone call(const Called& called, const Here& here, std::uint32_t depth) {
    if (!idle_[called.machine]) return go_through(called, here, depth);
    const std::pair key(called.machine, called.given);
    auto at = done_.find(key);
    if (at == done_.end()) {
      Here from;
      from.ways = Ways::free(), from.behind = from.fresh = {Pick{}};
      const Led before = std::exchange(led_[Pick{}], {});
      Gone gone = go_through(called, std::move(from), depth);
      gone.led = std::exchange(led_[Pick{}], before);
      at = done_.emplace(key, std::move(gone)).first;
    }
    Gone out;
    for (const Pick& p : here.fresh) {
      Led& led = led_[p];
      led.may |= at->second.led.may;
      if (nothing_asked(here.ways)) led.sure |= at->second.led.sure;
    }
    out.led = at->second.led;
    for (const auto& [with, exit] : at->second.exits) {
      Here there = here;
      there.ways = both(here.ways, exit.ways);
      if (exit.fresh.empty()) there.fresh.clear();
      if (there.ways.any()) out.exits.emplace(with, std::move(there));
    }
    return out;
  }

  void go_on(Machine& m, std::uint32_t state, Here here) {
    const Talk::State& s = talk_.states()[state];
    Case first;
    first.here = here, first.kept = here.kept;
    std::optional<Called> called;
    if (do_calls(m, s.begins, first.here, first, &called)) return;
    seen(state, first.here.up);
    static_cast<void>(do_calls(m, s.lasts, first.here, first, &called));
    std::vector<Case> cases;
    if (!called && first.begun) {  // a part goes on beside the state, and may be over while that waits for it
      first.here.over = 0;
      const auto part = machines_.numbered(*first.begun);
      Gone gone = part ? call({*part, {}, {}}, first.here, m.depth + 1) : Gone{};
      Case out = first;
      out.here.up.insert(gone.lists.begin(), gone.lists.end());
      if (part && (!idle_[*part] || (gone.led.may & (kLines | kList | kCalls)) != 0)) out.here.fresh.clear();
      cases.push_back(std::move(out));
      m.gone.lists.insert(gone.lists.begin(), gone.lists.end());
      for (auto& [with, there] : gone.exits) {
        Case over = first;
        over.here = std::move(there), over.here.over = *first.begun;
        cases.push_back(std::move(over));
      }
    } else if (!called) {
      cases.push_back(std::move(first));
    } else {
      Gone gone = call(*called, first.here, m.depth + 1);
      Case out = first;
      out.out = true;
      out.here.up.insert(gone.lists.begin(), gone.lists.end());
      if (!idle_[called->machine] || (gone.led.may & (kLines | kList | kCalls)) != 0) out.here.fresh.clear();
      cases.push_back(std::move(out));
      m.gone.lists.insert(gone.lists.begin(), gone.lists.end());
      for (auto& [with, there] : gone.exits) {
        Case back = first;
        back.here = std::move(there), back.out = false, back.came = true, back.with = with;
        cases.push_back(std::move(back));
      }
    }
    for (Case& c : cases) {
      if (s.branches.count == 0) {
        if (only_after_) happens(c.here, c.here.ways, kNothing, true);
        else if (c.out != std::optional(true) && !(c.begun && c.here.over == 0)) join(m.gone.exits[std::nullopt], c.here);
        continue;
      }
      go_on(m, state, c);
    }
  }

  // With each answer that may have been given, where the state asks for it.
  void go_on(Machine& m, std::uint32_t state, const Case& c) {
    std::map<Pick, Ways> given;
    bool open = false;               // a list is up, and nothing chosen
    std::set<std::int64_t> open_on;  // and which questions are about it
    if (const auto asks = asks_.find(state); asks != asks_.end()) {
      for (const std::int64_t asked : asks->second) {
        for (const std::uint32_t l : c.here.up) {
          if (question(l) != asked) continue;
          open = true, open_on.insert(asked);
          asked_.insert(l);
          for (const Row& r : lists_[l].rows) join(given.try_emplace(Pick{l, r.answer}, Ways::none()).first->second, r.ways);
        }
        // Chosen on the way here. That answer was there, though the state may be reached without it as well.
        for (const Pick& p : c.here.picked) {
          if (question(p.list) != asked) continue;
          for (const Row& r : lists_[p.list].rows) {
            if (r.answer == p.answer) join(given.try_emplace(p, Ways::none()).first->second, r.ways);
          }
        }
      }
    }
    std::vector<std::uint8_t> undecided;
    if (only_after_) {  // it is chosen, and stays so
      if (given.empty() || open) {
        Case with = c;
        with.picked = true;
        return open ? happens(with.here, with.here.ways, kNothing, true) : take(m, state, with);
      }
      for (const auto& [pick, ways] : given) {
        Case with = c;
        with.chosen = pick, with.picked = true;
        std::erase_if(with.here.fresh, [&](const Pick& p) { return p != pick && given.contains(p); });
        take(m, state, with);
      }
      return;
    }
    if (open || given.empty()) {
      Case none = c;
      std::erase_if(none.here.picked, [&](const Pick& p) { return open_on.contains(question(p.list)); });
      take(m, state, none);
      undecided = std::move(none.went);
    }
    for (const auto& [pick, ways] : given) {
      Case with = c;
      with.chosen = pick, with.here.ways = both(c.here.ways, ways);
      if (open) with.undecided = &undecided;
      if (!with.here.ways.any()) continue;
      take(m, state, with);
      if (!open || with.went != undecided) decides_.insert(pick);
    }
  }
  void take(Machine& m, std::uint32_t state, Case& c) {
    const TalkKnown k = known(c);
    TalkWords words(m.given, &k, &c.kept);
    if (c.out == std::optional(true)) words.still_out();
    if (c.came) words.came_back_with(c.with);
    static_cast<void>(take(m, state, talk_.states()[state].branches, c.here, c, words, c.picked, 0));
  }

  // Whether the answer that was given makes a difference so far. Where it doesn't, the way with none given is the same.
  static bool decided(const Case& c) {
    if (!c.chosen || c.undecided == nullptr) return true;
    const auto& none = *c.undecided;
    return none.size() < c.went.size() || !std::equal(c.went.begin(), c.went.end(), none.begin());
  }

  // Gives the ways on which none of them is taken.
  Ways take(Machine& m, std::uint32_t state, const Talk::Range& branches, const Here& here, Case& c, TalkWords& words,
            bool picked, std::uint32_t depth) {
    if (depth > limits_.max_depth) return out_.cut_short = true, here.ways;
    Ways rest = Ways::free();  // what the branches before said no to
    for (std::uint32_t i = 0; i < branches.count && rest.any(); ++i) {
      const Talk::Branch& b = talk_.branches()[talk_.ways_on()[branches.first + i]];
      if (!spend(1 + b.words.size())) break;
      const Condition holds = said(words, b.words);
      c.went.push_back(static_cast<std::uint8_t>((holds.yes.any() ? 1 : 0) + (holds.no.any() ? 2 : 0)));
      Here on = here;
      on.ways = both(here.ways, both(rest, holds.yes));
      rest = both(rest, holds.no);
      if (!on.ways.any()) continue;
      bool its = picked;
      const auto settle = [&] {
        if (c.asked) on.to.clear();
        if (c.chosen && !its && decided(c)) pick(on, *c.chosen), its = true;
      };
      settle();
      if (do_calls(m, b.calls, on, c, nullptr)) continue;
      // It stays, or goes on asking: also about what went up just now.
      if (b.to == Talk::kNone || b.within.count != 0) seen(state, on.up);
      if (b.within.count != 0) {
        const bool asked = c.asked;
        on.ways = take(m, state, b.within, on, c, words, its, depth + 1);
        if (asked != c.asked || c.chosen) settle();
      }
      if (b.to != Talk::kNone && on.ways.any() && (!c.chosen || its)) lead(m, state, b.to, std::move(on), c);
    }
    return both(here.ways, rest);
  }
  // That these lists are up while the state is on: whoever plays sees them if it asks about them.
  void seen(std::uint32_t state, const std::set<std::uint32_t>& up) {
    const auto asks = asks_.find(state);
    if (asks == asks_.end()) return;
    for (const std::uint32_t l : up) {
      if (asks->second.contains(question(l))) seen_.insert(l);
    }
  }
  void pick(Here& here, const Pick& p) {
    forget(here, question(p.list));
    here.picked.insert(p);
    here.behind = here.fresh = {p};
  }
  // Another list, or an answer, takes the place of what the question was about.
  void forget(Here& here, std::int64_t asked) {
    std::erase_if(here.up, [&](std::uint32_t l) { return question(l) == asked && (taken_down_.insert(l), true); });
    std::erase_if(here.picked, [&](const Pick& p) { return question(p.list) == asked; });
  }

  void lead(Machine& m, std::uint32_t from, std::uint32_t to, Here on, Case& c) {
    if (do_calls(m, talk_.states()[from].ends, on, c, nullptr)) return;
    const auto& turn = order_[m.which].turn;
    const auto its = turn.find(to);
    if (its == turn.end()) return;  // of another machine
    const bool round = its->second <= turn.at(from);
    if (only_after_ && (round || on.fresh.empty())) return happens(on, on.ways, kNothing, true);
    on.ways.wait(), on.kept = c.kept;
    if (!round) {
      join(m.at[to], on);
    } else if (!on.to.empty() || !m.been.contains(to)) {
      join(m.again[to], on);
    } else if (!on.fresh.empty()) {
      join(m.after[to], on);
    }
  }

  // That something happens on `when`, and `surely` whenever it comes here: of the choices since which nothing had.
  void happens(Here& here, const Ways& when, std::uint8_t what, bool surely) {
    for (const Pick& p : here.fresh) {
      Led& led = led_[p];
      led.may |= what;
      if (nothing_asked(when)) led.sure |= what;
    }
    if (surely && what != kBeside) here.fresh.clear();
  }

  // Whether they said what the machine comes back with: then it is over.
  bool do_calls(Machine& m, const Talk::Range& calls, Here& here, Case& c, std::optional<Called>* called) {
    if (calls.count == 0) return false;
    const TalkKnown k = known(c);
    bool back = false;
    for (std::uint32_t i = 0; i < calls.count && here.ways.any(); ++i) {
      const std::uint32_t which = calls.first + i;
      const Talk::Call& its = talk_.calls()[which];
      TalkWords words(m.given, &k, &c.kept);
      const bool asks = now_.if_bank != 0 && its.bank == now_.if_bank;
      Condition holds = Condition::nothing(true);
      Given numbers, fixed;
      for (std::uint32_t n = 0; n < its.numbers.count; ++n) {
        const auto bytes = talk_.numbers()[its.numbers.first + n];
        if (!spend(1 + bytes.size())) return true;
        if (asks && n == 0) holds = said(words, bytes);
        else numbers.push_back(number(words, bytes)), fixed.push_back(in_script(m, bytes));
      }
      const Ways when = both(here.ways, holds.yes);
      if (!when.any()) continue;
      const bool surely = !holds.no.any();
      if (its.bank == kTalkMachines) {
        const auto machine = machines_.of(its);
        if (!machine) continue;
        if (called != nullptr) {
          *called = Called{*machine, std::move(numbers), std::move(fixed)};
        } else {  // none is looked for here: what it does counts, and what it comes back with isn't asked
          Gone gone = call({*machine, std::move(numbers), std::move(fixed)}, here, m.depth + 1);
          m.gone.lists.insert(gone.lists.begin(), gone.lists.end());
          Here after;
          for (const auto& [with, there] : gone.exits) join(after, there);
          here = std::move(after);
        }
      } else if (returns(its) && only_after_) {
        happens(here, when, kNothing, true), back = true;
      } else if (returns(its)) {
        join(m.gone.exits[numbers.empty() ? std::nullopt : numbers.front()], here);
        back = true;
      } else if (begins(its)) {
        if (numbers.size() != 1 || !numbers[0]) continue;
        if (called != nullptr) {
          c.begun = numbers[0];
        } else if (const auto part = machines_.numbered(*numbers[0])) {  // gone through at once, to where it is over
          Gone gone = call({*part, {}, {}}, here, m.depth + 1);
          m.gone.lists.insert(gone.lists.begin(), gone.lists.end());
          Here after;
          for (const auto& [with, there] : gone.exits) join(after, there);
          here = std::move(after), here.over = *numbers[0];
        }
      } else if (does(its)) {
        does_one(m, which, its.kind, numbers, when, surely, here);
      }
    }
    return back;
  }

  void does_one(Machine& m, std::uint32_t call, std::int32_t kind, const Given& numbers, const Ways& when, bool surely,
                Here& here) {
    if (now_.says_bank == kTalkDoes && kind == now_.says_kind) {
      if (numbers.empty() || !numbers[0] || *numbers[0] > 0) happens(here, when, kLines, surely);  // else it is no line's
    } else if (const auto choice = choice_of(kind)) {
      offer(m, call, *choice, kind == now_.choices[*choice].offers, numbers, when, surely, here);
    } else if (opens(kind)) {
      open_up(kind, numbers, when, here);
      happens(here, when, kCalls, surely);
    } else if (std::find(now_.common.begin(), now_.common.end(), kind) == now_.common.end()) {
      happens(here, when, kBeside, surely);
    }
  }

  // A number that comes out with nothing asked.
  static std::optional<std::int64_t> in_script(const Machine& m, std::span<const std::byte> bytes) {
    TalkWords words(m.fixed);
    const auto value = words.work_out(bytes);
    return value ? TalkWords::number(*value) : std::nullopt;
  }

  // FNV-1a, over the number of the machine, which of its states the call stands in, and what the script hands it.
  [[nodiscard]] std::uint32_t mark_of(const Machine& m, std::uint32_t call) const {
    std::uint32_t mark = 2'166'136'261u;
    const auto take = [&mark](std::int64_t n) {
      for (int byte = 0; byte < 8; ++byte) mark = (mark ^ (static_cast<std::uint64_t>(n) >> (8 * byte) & 0xff)) * 16'777'619u;
    };
    take(talk_.machines()[m.which].number), take(stands_[call]);
    for (const auto& n : m.fixed) take(n.has_value() ? 1 : 0), take(n.value_or(0));
    return mark;
  }

  std::optional<std::uint32_t> list_of(const Machine& m, std::uint32_t call, std::size_t choice, const Here& here) {
    const std::uint32_t mark = mark_of(m, call);
    const auto at = list_at_.find({call, m.given, mark, here.behind});
    if (at != list_at_.end()) return at->second;
    if (lists_.size() >= limits_.max_lists) return out_.cut_short = true, std::nullopt;
    const auto its = static_cast<std::uint32_t>(lists_.size());
    lists_.push_back({choice, here.behind, std::nullopt, mark, {}, {}});
    list_at_.emplace(std::tuple(call, m.given, mark, here.behind), its);
    return its;
  }

  void offer(Machine& m, std::uint32_t call, std::size_t choice, bool puts_up, const Given& numbers, const Ways& when,
             bool surely, Here& here) {
    const TalkChoice& its = now_.choices[choice];
    if (only_after_) {  // a list once more: with the question about it, what the answer comes to is settled
      if (!puts_up) return;
      for (std::uint32_t l = 0; l < lists_.size(); ++l) {
        if (question(l) == its.question) return void(here.up.insert(l));
      }
      return happens(here, when, kNothing, surely);
    }
    const bool box = !its.always.empty();
    if (box || !puts_up || here.to.empty()) {
      const auto list = list_of(m, call, choice, here);
      if (!list) return;
      if (!puts_up) {  // what was asked about stands until a row is put up
        if (!here.to.empty()) forget(here, its.question);
        here.to = {*list};
        return;
      }
      if (box) {
        forget(here, its.question);
        here.up.insert(*list), m.gone.lists.insert(*list);
        if (numbers.size() > 1) lists_[*list].says = numbers[1];
        for (const std::int64_t answer : its.always) put(*list, {answer, std::nullopt, when});
        return happens(here, when, kList, surely);
      }
      here.to = {*list};
    }
    forget(here, its.question);
    here.up.insert(here.to.begin(), here.to.end()), m.gone.lists.insert(here.to.begin(), here.to.end());
    if (numbers.empty() || !numbers[0]) {
      out_.unsaid = true;
    } else {
      for (const std::uint32_t l : here.to) put(l, {*numbers[0], numbers.size() > 1 ? numbers[1] : std::nullopt, when});
    }
    happens(here, when, kList, surely);
  }
  void put(std::uint32_t list, Row row) {
    auto& rows = lists_[list].rows;
    const auto at = std::find_if(rows.begin(), rows.end(),
                                 [&](const Row& r) { return r.answer == row.answer && r.text == row.text; });
    if (at != rows.end()) return join(at->ways, row.ways);
    if (rows_ >= limits_.max_rows) return void(out_.cut_short = true);
    ++rows_, rows.push_back(std::move(row));
  }
  void open_up(std::int32_t kind, const Given& numbers, const Ways& when, const Here& here) {
    if (numbers.size() != 2 || !numbers[0] || !numbers[1]) {
      out_.unsaid = true;
      return;
    }
    for (const Pick& p : here.behind) {
      if (p.list == kStart) continue;
      auto& opens = lists_[p.list].opens;
      const auto [at, fresh] = opens.try_emplace({p.answer, kind, *numbers[0], *numbers[1]}, Ways::none());
      if (fresh && ++opens_ > limits_.max_rows) {
        opens.erase(at), out_.cut_short = true;
        return;
      }
      join(at->second, when);
    }
  }

  [[nodiscard]] Leads leads(const Pick& p) const {
    if (asked_.contains(p.list) && !decides_.contains(p)) return Leads::Leaves;
    const auto at = led_.find(p);
    if (at == led_.end()) return Leads::Unknown;
    constexpr std::uint8_t kSome = kLines | kList | kCalls;
    const std::uint8_t did = (at->second.sure & kSome) != 0 ? at->second.sure : at->second.may;
    switch (did & kSome) {
      case kLines: return Leads::Lines;
      case kList: return Leads::List;
      case kCalls: return Leads::Calls;
      case 0: return (did & kBeside) != 0 ? Leads::Calls : (did & kNothing) != 0 ? Leads::Nothing : Leads::Unknown;
      default: return Leads::Unknown;
    }
  }

  TalkChoices told() {
    std::vector<std::uint32_t> place(lists_.size(), kStart);
    std::uint32_t count = 0;
    for (std::size_t l = 0; l < lists_.size(); ++l) {
      // One that was taken down before any state asked about it is nothing that anybody sees.
      const auto its = static_cast<std::uint32_t>(l);
      const bool seen = limits_.unseen || asked_.contains(its) || seen_.contains(its) || !taken_down_.contains(its);
      if (seen && !lists_[l].rows.empty()) place[l] = count++;
    }
    for (std::uint32_t l = 0; l < lists_.size(); ++l) {
      if (place[l] == kStart) continue;
      const List& its = lists_[l];
      TalkChoices::List list;
      list.question = question(l), list.mark = its.mark, list.box = !now_.choices[its.choice].always.empty(), list.says = its.says;
      for (const Pick& p : its.behind) {
        if (p.list == kStart) list.first = true;
        else list.under.emplace_back(place[p.list], p.answer);
      }
      for (const Row& r : its.rows) {
        TalkChoices::Row row{r.answer, r.text, nothing_asked(r.ways), {}, {}, leads({l, r.answer})};
        std::set<std::int64_t> asks;
        for (const Ways::Way& way : r.ways.each()) {
          for (const Need& n : way) {
            if (n.flag >= kOpenFrom && n.flag - kOpenFrom < opened_.size() && opened_[n.flag - kOpenFrom] != 0) {
              asks.insert(opened_[n.flag - kOpenFrom]);
            }
          }
        }
        row.asks.assign(asks.begin(), asks.end());
        for (const auto& [what, ways] : its.opens) {
          const auto& [answer, kind, first, last] = what;
          if (answer == r.answer) row.opens.push_back({kind, first, last, nothing_asked(ways)});
        }
        list.rows.push_back(std::move(row));
      }
      out_.lists.push_back(std::move(list));
    }
    out_.work = limits_.max_work - left_;
    return std::move(out_);
  }

  const Talk& talk_;
  const TalkNow& now_;
  const TalkChoiceLimits& limits_;
  const TalkMachines machines_;
  std::uint64_t left_;
  std::vector<TalkOrder> order_;
  std::vector<bool> idle_;
  std::vector<std::uint32_t> stands_;  // of a call: which of its machine's states it is in
  std::map<std::uint32_t, std::set<std::int64_t>> asks_;  // of a state
  std::map<std::pair<std::uint32_t, Given>, Gone> done_;  // of the idle ones
  std::set<std::pair<std::uint32_t, Given>> going_;
  std::vector<List> lists_;
  std::map<std::tuple<std::uint32_t, Given, std::uint32_t, std::set<Pick>>, std::uint32_t> list_at_;
  std::size_t rows_ = 0, opens_ = 0;
  std::map<Pick, Led> led_;
  std::set<std::uint32_t> asked_;  // lists whose question was asked while they were up, and what it leads to gone through
  std::set<std::uint32_t> taken_down_;
  std::set<std::uint32_t> seen_;   // or only seen: put up, or taken down again, while the state that asks was on
  std::set<Pick> decides_;         // answers that led another way than none
  std::map<std::tuple<std::int64_t, std::uint64_t, std::int64_t, std::int64_t>, std::uint32_t> open_;
  std::vector<std::int64_t> opened_;  // the question of each, 0 for none
  std::uint64_t word_ = 0;            // the words being worked out
  std::int64_t ordinal_ = 0;
  // Going on behind an answer that went back to where the script has been: only to find out what it comes to first.
  bool only_after_ = false;
  TalkChoices out_;
};

}  // namespace

TalkChoices talk_choices(const Talk& talk, const TalkNow& now, const TalkChoiceLimits& limits) {
  return Walk(talk, now, limits).all();
}

}  // namespace en::dk
