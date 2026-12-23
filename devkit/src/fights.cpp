#include "en/dk/fights.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <span>

#include "little.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::u32;
using little::u8;

// The game's numbers for what a step does, as leads (ER08 §4.1) that the player's own files bear out: a bar's name is
// one of the game's names, and its character stands in the map.
constexpr std::uint32_t kStarts = 2000, kStart = 0, kStartShared = 6;
constexpr std::uint32_t kActs = 2003, kBar = 11, kFall = 12, kLesserFall = 15;
constexpr std::array<std::uint32_t, 3> kSetFlag = {2, 66, 69};

bool known_to_set(const Script::Step& s) noexcept {
  return s.bank == kActs && std::find(kSetFlag.begin(), kSetFlag.end(), s.kind) != kSetFlag.end();
}
bool is_start(const Script::Step& s) noexcept {
  return s.bank == kStarts && (s.kind == kStart || s.kind == kStartShared);
}
bool is_bar(const Script::Step& s) noexcept { return s.bank == kActs && s.kind == kBar; }
bool is_fall(const Script::Step& s) noexcept { return s.bank == kActs && (s.kind == kFall || s.kind == kLesserFall); }
// Any other act on three numbers may be one that sets a flag: which it is shows over all the scripts.
bool may_set(const Script::Step& s) noexcept {
  return known_to_set(s) || (s.bank == kActs && s.numbers.size() == 12 && !is_bar(s) && !is_fall(s));
}
bool is_read(const Script::Step& s) noexcept { return is_start(s) || is_bar(s) || is_fall(s) || may_set(s); }

class Walk {
 public:
  Walk(const Script& script, const Script* shared, const FightLimits& limits, Fights& out)
      : script_(script), shared_(shared), limits_(limits), out_(out) {}

  void all() {
    // An event that another of the same file starts is gone through as it is started. The rest the game starts itself.
    std::set<const Script::Event*> started;
    for (const Script::Event& e : script_.events()) {
      const auto steps = script_.steps_of(e);
      for (std::size_t i = 0; i < steps.size(); ++i) {
        if (steps[i].bank != kStarts || steps[i].kind != kStart || steps[i].numbers.size() < 8) continue;
        if (const Script::Event* const other = script_.find(u32(steps[i].numbers, 4)); other != &e) started.insert(other);
      }
    }
    for (const Script::Event& e : script_.events()) {
      if (!started.contains(&e)) run(script_, e, {}, 0);
    }
  }

 private:
  struct Met {
    std::uint32_t number = 0, kind = 0;
    std::size_t step = 0;
  };

  void run(const Script& in, const Script::Event& e, Bytes given, std::uint32_t depth) {
    const auto steps = in.steps_of(e);
    const auto handed = in.puts_of(e);
    if (depth >= limits_.max_depth || !spend(steps.size() + handed.size())) {
      out_.cut_short = true;
      return;
    }
    ++out_.runs;
    std::multimap<std::uint32_t, const Script::Put*> puts;
    for (const Script::Put& p : handed) {
      if (is_read(steps[p.step])) puts.emplace(p.step, &p);
    }
    std::vector<Met> flags, falls;
    std::vector<std::byte> own;
    for (std::size_t i = 0; i < steps.size(); ++i) {
      Script::Step s = steps[i];
      if (!is_read(s)) continue;
      if (!spend(s.numbers.size() / 64)) return;  // the few that the game's own steps have cost nothing
      const auto [first, last] = puts.equal_range(static_cast<std::uint32_t>(i));
      if (first != last) {
        own.assign(s.numbers.begin(), s.numbers.end());
        bool enough = true;
        for (auto p = first; p != last; ++p) {
          const Script::Put& put = *p->second;
          enough = enough && little::fits(given, put.from, put.bytes);
          if (enough) std::copy_n(given.begin() + put.from, put.bytes, own.begin() + put.to);
        }
        if (!enough) {
          ++out_.short_of;
          continue;
        }
        s.numbers = own;
      }
      if (is_start(s)) {
        start(in, s, depth);
      } else if (may_set(s)) {
        if (const auto flag = flag_of(s)) flags.push_back({*flag, s.kind, i});
      } else if (is_fall(s)) {
        if (s.numbers.size() < 4) {
          ++out_.odd;
        } else {
          falls.push_back({u32(s.numbers, 0), s.kind, i});
        }
      } else {
        bar(e, s.numbers);
      }
    }
    out_.falls += static_cast<std::uint32_t>(falls.size());
    if (!spend(std::uint64_t{falls.size()} * flags.size())) return;
    for (const Met& fall : falls) {
      for (const Met& flag : flags) {
        add({Fight::What::Fall, flag.step > fall.step, flag.kind, e.number, fall.number, flag.number});
      }
      if (flags.empty()) add({Fight::What::Fall, false, 0, e.number, fall.number, 0});
    }
  }

  void start(const Script& in, const Script::Step& s, std::uint32_t depth) {
    if (s.numbers.size() < 8) {
      ++out_.odd;
      return;
    }
    const Script* const where = s.kind == kStartShared ? shared_ : &in;
    const Script::Event* const e = where != nullptr ? where->find(u32(s.numbers, 4)) : nullptr;
    if (e == nullptr) {
      ++out_.lost;
      return;
    }
    const std::vector<std::byte> given(s.numbers.begin() + 8, s.numbers.end());
    run(*where, *e, given, depth + 1);
  }

  void bar(const Script::Event& e, Bytes numbers) {
    if (numbers.size() < 16) {
      ++out_.odd;
    } else if (u8(numbers, 0) == 0) {
      ++out_.hidden;
    } else if (const std::uint32_t entity = u32(numbers, 4), name = u32(numbers, 12); entity == 0 || name == 0) {
      ++out_.nameless;
    } else {
      add({Fight::What::Bar, false, kBar, e.number, entity, name});
    }
  }

  // The flag that is set. None when it is taken back, or when the number is no flag's but one of the event's own.
  std::optional<std::uint32_t> flag_of(const Script::Step& s) {
    std::uint32_t of = 0xff, flag = 0, on = 0;
    if (s.numbers.size() == 12) {
      of = u8(s.numbers, 0), flag = u32(s.numbers, 4), on = u8(s.numbers, 8);
    } else if (s.numbers.size() == 8) {
      of = 0, flag = u32(s.numbers, 0), on = u8(s.numbers, 4);
    }
    if (of > 2 || on > 1) {
      out_.odd += known_to_set(s) ? 1 : 0;
      return std::nullopt;
    }
    return of == 0 && on == 1 && flag != 0 ? std::optional(flag) : std::nullopt;
  }

  // What a file can make this do has an end, whatever it says.
  bool spend(std::uint64_t work) {
    if (work > limits_.max_work - gone_) return out_.cut_short = true, false;
    gone_ += work;
    return true;
  }

  void add(const Fight& f) {
    if (seen_.contains(f)) return;
    if (out_.fights.size() >= limits_.max_fights) {
      out_.cut_short = true;
      return;
    }
    seen_.insert(f);
    out_.fights.push_back(f);
  }

  const Script& script_;
  const Script* shared_;
  const FightLimits& limits_;
  Fights& out_;
  std::uint64_t gone_ = 0;
  std::set<Fight> seen_;
};

}  // namespace

Fights read_fights(const Script& script, const Script* shared, const FightLimits& limits) {
  Fights out;
  Walk(script, shared, limits, out).all();
  return out;
}

}  // namespace en::dk
