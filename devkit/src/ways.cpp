#include "ways.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace en::dk {
namespace {

using Way = Ways::Way;

bool before(const Need& a, const Need& b) noexcept { return a.flag != b.flag ? a.flag < b.flag : a.again < b.again; }

// False when the way already needs the flag to be otherwise. What it needed before the event waited gives way, or with
// `keep` stays, and the need of now stands beside it.
bool add(Way& way, Need need, bool keep) {
  const auto at = std::lower_bound(way.begin(), way.end(), need, before);
  if (at == way.end() || at->flag != need.flag) {
    way.insert(at, need);
    return true;
  }
  const auto next = std::next(at);
  const auto last = next != way.end() && next->flag == need.flag ? next : at;
  if (last->set != need.set && !last->past) return false;
  if (keep && !last->again && last->set != need.set) {
    need.again = true;
    way.insert(next, need);
  } else {
    last->set = need.set, last->past = need.past;
  }
  return true;
}

// How `b` stands to `a`. `more`: it needs all that `a` does. Else `idle` may be a need of `b` that it can do without
// beside `a`: `a` leads there with the flag the other way round, and needs nothing more than `b` does. "A, or not A and
// B" is "A, or B".
struct Beside {
  bool more = false;
  std::optional<std::size_t> idle;
};
Beside beside(const Way& a, const Way& b) {
  std::optional<std::size_t> turned;
  std::size_t at = 0;
  for (const Need& n : a) {
    while (at < b.size() && before(b[at], n)) ++at;
    if (at == b.size() || before(n, b[at]) || (b[at].set != n.set && turned)) return {};
    if (b[at].set != n.set) turned = at;
  }
  return {!turned, turned};
}

}  // namespace

void Ways::wait() {
  for (Way& way : ways_) {
    for (Need& n : way) n.past = true;
  }
}

Ways Ways::both(const Ways& now) const { return with(now, false); }
Ways Ways::after(const Ways& now) const { return with(now, true); }
Ways Ways::with(const Ways& now, bool keep) const {
  const auto asks_nothing = [](const Ways& w) { return w.ways_.size() == 1 && w.ways_[0].empty() && !w.vague_; };
  if (asks_nothing(now)) return *this;
  if (asks_nothing(*this)) return now;
  Ways out = none();
  for (const Way& other : now.ways_) {
    Ways some = none();
    for (Way way : ways_) {
      if (std::all_of(other.begin(), other.end(), [&](const Need& n) { return add(way, n, keep); }))
        some.ways_.push_back(way);
    }
    some.vague_ = vague_ || now.vague_;
    some.settle();
    if (now.ways_.size() == 1) return some;
    out.join(some);
  }
  return out;
}

void Ways::join(const Ways& other) {
  if (!other.any()) return;
  if (!any()) vague_ = false;
  vague_ = vague_ || other.vague_;
  ways_.insert(ways_.end(), other.ways_.begin(), other.ways_.end());
  settle();
}

void Ways::settle() {
  for (bool changed = true; changed;) {
    changed = false;
    for (std::size_t a = 0; a < ways_.size(); ++a) {
      for (std::size_t b = 0; b < ways_.size();) {
        const Beside its = a == b ? Beside{} : beside(ways_[a], ways_[b]);
        if (its.more) {
          ways_.erase(ways_.begin() + static_cast<std::ptrdiff_t>(b));
          a -= b < a ? 1 : 0;
        } else if (its.idle) {
          ways_[b].erase(ways_[b].begin() + static_cast<std::ptrdiff_t>(*its.idle));
          changed = true;
        } else {
          ++b;
        }
      }
    }
  }
  const bool deep = std::any_of(ways_.begin(), ways_.end(), [](const Way& w) { return w.size() > kMostNeeds; });
  if (ways_.size() <= kMostWays && !deep && (!vague_ || ways_.size() < 2)) return;
  Way shared = ways_.front();
  for (const Way& other : ways_) {
    std::erase_if(shared, [&](Need& n) {
      const auto its = std::find_if(other.begin(), other.end(), [&](const Need& m) { return same(n, m); });
      if (its == other.end()) return true;
      n.past = n.past || its->past;
      return false;
    });
  }
  if (shared.size() > kMostNeeds) shared.resize(kMostNeeds);
  ways_ = {std::move(shared)}, vague_ = true;
}

Condition Condition::of(std::uint32_t flag, bool set) {
  return {Ways({Way{Need{flag, set}}}), Ways({Way{Need{flag, !set}}})};
}

Condition Condition::nothing(bool all) {
  return all ? Condition{Ways::free(), Ways::none()} : Condition{Ways::none(), Ways::free()};
}

void Condition::add(const Condition& c, bool all) {
  Ways& every = all ? yes : no;
  every = every.both(all ? c.yes : c.no);
  (all ? no : yes).join(all ? c.no : c.yes);
}

}  // namespace en::dk
