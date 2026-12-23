#include "en/dk/fights.hpp"

#include <cstddef>
#include <set>
#include <vector>

#include "event_walk.hpp"
#include "flag_steps.hpp"

namespace en::dk {
namespace {

using little::Bytes;
using little::u32;
using little::u8;

// The game's numbers for what a step does, as leads (ER08 §4.1) that the player's own files bear out: a bar's name is
// one of the game's names, and its character stands in the map.
constexpr std::uint32_t kBar = 11, kFall = 12, kLesserFall = 15;

bool is_bar(const Script::Step& s) noexcept { return s.bank == kActs && s.kind == kBar; }
bool is_fall(const Script::Step& s) noexcept { return s.bank == kActs && (s.kind == kFall || s.kind == kLesserFall); }
// Any other act on three numbers may be one that sets a flag: which it is shows over all the scripts.
bool may_set(const Script::Step& s) noexcept {
  return known_to_set(s) || (s.bank == kActs && s.numbers.size() == 12 && !is_bar(s) && !is_fall(s));
}

class FightReader {
 public:
  FightReader(const FightLimits& limits, Work& work, Fights& out) : limits_(limits), work_(work), out_(out) {}

  [[nodiscard]] bool reads(const Script::Step& s) const noexcept { return is_bar(s) || is_fall(s) || may_set(s); }

  class Run {
   public:
    Run(FightReader& to, const Script::Event& e, std::uint32_t) : to_(to), event_(e.number) {}

    void step(const Script::Step& s, std::size_t i) {
      if (may_set(s)) {
        flag(s, i);
      } else if (is_bar(s)) {
        bar(s.numbers);
      } else if (s.numbers.size() < 4) {
        ++to_.out_.odd;
      } else {
        falls_.push_back({u32(s.numbers, 0), s.kind, i});
      }
    }

    void end() {
      to_.out_.falls += static_cast<std::uint32_t>(falls_.size());
      if (!to_.work_.spend(std::uint64_t{falls_.size()} * flags_.size())) return;
      for (const Met& fall : falls_) {
        for (const Met& flag : flags_) {
          to_.add({Fight::What::Fall, flag.step > fall.step, flag.kind, event_, fall.number, flag.number});
        }
        if (flags_.empty()) to_.add({Fight::What::Fall, false, 0, event_, fall.number, 0});
      }
    }

   private:
    struct Met {
      std::uint32_t number = 0, kind = 0;
      std::size_t step = 0;
    };

    // Not a flag that is taken back, nor one of the event's own.
    void flag(const Script::Step& s, std::size_t i) {
      const auto set = flag_step(s);
      if (!set) {
        to_.out_.odd += known_to_set(s) ? 1 : 0;
      } else if (set->of == FlagStep::Of::Number && set->on && set->number != 0) {
        flags_.push_back({set->number, s.kind, i});
      }
    }

    void bar(Bytes numbers) {
      if (numbers.size() < 16) {
        ++to_.out_.odd;
      } else if (u8(numbers, 0) == 0) {
        ++to_.out_.hidden;
      } else if (const std::uint32_t entity = u32(numbers, 4), name = u32(numbers, 12); entity == 0 || name == 0) {
        ++to_.out_.nameless;
      } else {
        to_.add({Fight::What::Bar, false, kBar, event_, entity, name});
      }
    }

    FightReader& to_;
    std::uint32_t event_;
    std::vector<Met> flags_, falls_;
  };

 private:
  void add(const Fight& f) {
    if (seen_.contains(f)) return;
    if (out_.fights.size() >= limits_.max_fights) {
      out_.cut_short = true;
      return;
    }
    seen_.insert(f);
    out_.fights.push_back(f);
  }

  const FightLimits& limits_;
  Work& work_;
  Fights& out_;
  std::set<Fight> seen_;
};

}  // namespace

Fights read_fights(const Script& script, const Script* shared, const FightLimits& limits) {
  Fights out;
  Work work(limits.max_work, out);
  FightReader reader(limits, work, out);
  EventWalk(script, shared, limits.max_depth, work, reader, out).all();
  return out;
}

}  // namespace en::dk
