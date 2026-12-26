#include "en/dk/talk_ways.hpp"

#include <algorithm>
#include <cmath>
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
using How = WayAsk::How;
using Number = WayAsk::Number;
using Part = WayAsk::Part;

constexpr std::int64_t kAsksFlag = 15;  // the question whether a flag is set

bool holds(std::span<const std::int32_t> sorted, std::int64_t n) {
  return n >= INT32_MIN && n <= INT32_MAX && std::binary_search(sorted.begin(), sorted.end(), static_cast<std::int32_t>(n));
}

How told(TalkHow how) noexcept {
  switch (how) {
    case TalkHow::Same: return How::Same;
    case TalkHow::NotSame:
    case TalkHow::Bare: return How::NotSame;  // anything but 0
    case TalkHow::Above: return How::Above;
    case TalkHow::AtLeast: return How::AtLeast;
    case TalkHow::Below: return How::Below;
    case TalkHow::AtMost: return How::AtMost;
    case TalkHow::Otherwise: return How::Otherwise;
  }
  return How::Otherwise;
}

class Finder {
 public:
  explicit Finder(const TalkWaysAsk& ask) : ask_(ask) {
    for (const PersonsTalk& p : ask.people) whose_[p.talk].insert(p.person);
    for (const StepKind& k : ask.steps) {
      if (may_be_named(k, ask.leads)) steps_.insert(k);
    }
    for (const StepKind& k : ask.behind) {
      if (may_be_named(k, ask.leads)) behind_.insert(k);
    }
    for (const std::int64_t q : ask.questions) {
      if (q != kAsksFlag) questions_.insert(q);
    }
  }

  void script(const TalkToCount& t, std::uint64_t& left, TalkWaysFound& out) {
    const Talk& talk = *t.talk;
    const auto of = whose_.find(t.number);
    const TalkMachines machines(talk);
    TalkBefore before(talk, machines, ask_.leads, left);
    std::map<TalkWay, std::set<std::uint32_t>> here;  // and where it is: a call, or past them all a branch
    std::set<std::uint32_t> led_on;                   // branches that a step was told behind
    std::set<std::uint32_t> anothers;
    const auto add = [&](TalkWay way, std::uint32_t where) {
      if (of == whose_.end()) return void(here[std::move(way)].insert(where));
      way.another = false;
      for (const std::uint32_t person : of->second) way.person = person, here[way].insert(where);
    };
    const auto take = [&](std::uint32_t which, const Given& numbers) {
      const Talk::Call& c = talk.calls()[which];
      const bool named = steps_.contains({c.bank, c.kind});
      if (named && of == whose_.end()) anothers.insert(which);
      const bool always = named && of != whose_.end(), at_question = behind_.contains({c.bank, c.kind});
      if (!always && !at_question) return;
      TalkWay way;
      way.step = {c.bank, c.kind}, way.takes = c.numbers.count;
      for (std::size_t n = 0; n < std::min(way.numbers.size(), numbers.size()); ++n) {
        if (!numbers[n]) continue;
        if (secret(*numbers[n])) {
          way.held |= 1u << n;
        } else {
          way.numbers[n] = numbers[n];
        }
      }
      const Given none;
      TalkWords own(none);
      if (c.bank == ask_.leads.if_bank && c.numbers.count != 0) {
        static_cast<void>(own.work_out(talk.numbers()[c.numbers.first]));
      }
      const bool its_own = names(own.held);
      bool any = false;
      before.each(which, [&](const TalkBefore::Place& p, bool said) {
        any = true;
        const auto asks = before.asks(p);
        const bool asked = its_own || names(asks);
        if (!always && !asked) return;
        if (asked && p.branch != Talk::kNone) led_on.insert(p.branch);
        TalkWay one = way;
        one.said = said;
        tell(one, asks, p.own, own.held);
        add(std::move(one), which);
      });
      if (!any && (always || its_own)) {
        tell(way, {}, {}, own.held);
        add(std::move(way), which);
      }
    };
    go_through_talk(talk, machines, take, [](const TalkWords&) {});
    // Where a named question is asked and none of the steps comes right behind it.
    if (!questions_.empty()) {
      for (const TalkBefore::Place& p : before.branches()) {
        if (led_on.contains(p.branch)) continue;
        const auto asks = before.asks(p);
        const bool its = std::any_of(p.own.begin(), p.own.end(),
                                     [&](const Talk::Range& r) { return names(asks.subspan(r.first, r.count)); });
        if (!its) continue;
        TalkWay way;
        tell(way, asks, p.own, {});
        add(std::move(way), static_cast<std::uint32_t>(talk.calls().size()) + p.branch);
      }
    }
    out.cut_short |= before.cut_short();
    out.others += static_cast<std::uint32_t>(anothers.size());
    out.scripts += !here.empty();
    for (const auto& [way, places] : here) {
      auto& [scripts, times] = all_[way];
      ++scripts, times += static_cast<std::uint32_t>(places.size());
    }
  }

  void give(TalkWaysFound& out) const {
    for (const bool another : {false, true}) {
      for (const auto& [way, n] : all_) {
        if (way.another == another) out.ways.push_back({way, n.first, n.second});
      }
    }
  }

 private:
  [[nodiscard]] bool secret(std::int64_t n) const { return holds(ask_.rows, n) || holds(ask_.texts, n); }
  [[nodiscard]] bool names(std::span<const TalkHeld> asks) const {
    return std::any_of(asks.begin(), asks.end(), [&](const TalkHeld& h) { return questions_.contains(h.question); });
  }

  [[nodiscard]] WayAsk one(const TalkHeld& h, Part part) const {
    WayAsk a;
    a.part = part, a.how = told(h.how), a.either = h.either, a.question = h.question, a.flag = h.flag;
    const auto with = h.how == TalkHow::Bare ? std::optional<double>(0) : h.with;
    if (!with) return a;
    const double whole = std::floor(*with), thousandths = std::round(*with * 1'000);
    if (!(std::abs(*with) <= INT32_MAX)) return a;  // none that a script would hold an answer against
    if (whole == *with) {
      a.with = static_cast<std::int64_t>(whole), a.number = Number::Whole;
      const bool yes_or_no = a.with == 0 || a.with == 1;  // which say nothing of a line, whatever rows there are
      if (!yes_or_no && secret(a.with)) a.with = 0, a.number = Number::HeldBack;
    } else if (std::abs(thousandths) <= INT32_MAX) {
      a.with = static_cast<std::int64_t>(thousandths), a.number = Number::Thousandths;
    }
    return a;
  }

  void tell(TalkWay& way, std::span<const TalkHeld> asks, std::span<const Talk::Range> own,
            std::span<const TalkHeld> steps) const {
    std::vector<WayAsk> all;
    std::set<std::uint32_t> flags;
    const auto put = [&](const TalkHeld& h, Part part) {
      if (h.question == kAsksFlag) flags.insert(h.flag);
      if (WayAsk a = one(h, part); std::find(all.begin(), all.end(), a) == all.end()) all.push_back(a);
    };
    for (std::uint32_t i = 0; i < asks.size(); ++i) {
      const bool its = std::any_of(own.begin(), own.end(),
                                   [&](const Talk::Range& r) { return i >= r.first && i - r.first < r.count; });
      put(asks[i], its ? Part::Taken : Part::Before);
    }
    for (const TalkHeld& h : steps) put(h, Part::Step);
    if (flags.size() > TalkWay::kMostFlags) {
      std::erase_if(all, [](const WayAsk& a) { return a.question == kAsksFlag; });
      all.push_back({.how = How::TooMany, .number = Number::Whole, .question = kAsksFlag,
                     .with = static_cast<std::int64_t>(flags.size())});
    }
    if (all.size() > TalkWay::kMostAsks) {
      // What was asked last, and what is named, says the most.
      way.left_out = static_cast<std::uint32_t>(all.size() - TalkWay::kMostAsks);
      std::uint32_t still = way.left_out;
      std::erase_if(all, [&](const WayAsk& a) { return still != 0 && !questions_.contains(a.question) && still-- != 0; });
      way.left_out -= still;
      if (all.size() > TalkWay::kMostAsks) {
        way.left_out += static_cast<std::uint32_t>(all.size() - TalkWay::kMostAsks);
        all.erase(all.begin(), all.end() - static_cast<std::ptrdiff_t>(TalkWay::kMostAsks));
      }
    }
    way.asks = std::move(all);
  }

  const TalkWaysAsk& ask_;
  std::map<std::uint32_t, std::set<std::uint32_t>> whose_;  // by a talk's number
  std::set<StepKind> steps_, behind_;
  std::set<std::int64_t> questions_;
  std::map<TalkWay, std::pair<std::uint32_t, std::uint32_t>> all_;
};

}  // namespace

TalkWaysFound find_talk_ways(std::span<const TalkToCount> talks, const TalkWaysAsk& ask, std::uint64_t max_work) {
  TalkWaysFound out;
  Finder finder(ask);
  for (const TalkToCount& t : talks) finder.script(t, max_work, out);
  finder.give(out);
  return out;
}

}  // namespace en::dk
