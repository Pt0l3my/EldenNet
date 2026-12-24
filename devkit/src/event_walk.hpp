#pragma once
// Goes through a script's events as they are started (en/dk/walked.hpp). What is looked for is the Reader's:
//   bool reads(const Script::Step&)            whether a step is looked at; a start always is
//   Reader::Run(Reader&, event, slot)          one event being gone through; `slot` is the number its start gives it
//   run.step(step, i)                          the event's i-th step, with the numbers handed over in their places
//   run.end()
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "en/dk/script.hpp"
#include "en/dk/walked.hpp"
#include "little.hpp"

namespace en::dk {

// What a file can make a reader do has an end, whatever it says.
class Work {
 public:
  Work(std::uint64_t most, Walked& out) noexcept : left_(most), out_(out) {}
  bool spend(std::uint64_t work) noexcept {
    if (work > left_) return out_.cut_short = true, false;
    left_ -= work;
    return true;
  }

 private:
  std::uint64_t left_;
  Walked& out_;
};

template <class Reader>
class EventWalk {
 public:
  // `shared` holds the events that every map's script may start; nullptr when it can't be read.
  EventWalk(const Script& script, const Script* shared, std::uint32_t max_depth, Work& work, Reader& reader, Walked& out)
      : script_(script), shared_(shared), max_depth_(max_depth), work_(work), reader_(reader), out_(out) {}

  void all() {
    // An event that another of the same file starts is gone through as it is started. The rest the game starts itself.
    std::set<const Script::Event*> started;
    for (const Script::Event& e : script_.events()) {
      for (const Script::Step& s : script_.steps_of(e)) {
        if (s.bank != kStarts || s.kind != kStart || s.numbers.size() < 8) continue;
        if (const Script::Event* const other = script_.find(little::u32(s.numbers, 4)); other != &e) started.insert(other);
      }
    }
    for (const Script::Event& e : script_.events()) {
      if (!started.contains(&e)) run(script_, e, 0, {}, 0);
    }
  }

 private:
  // The game's numbers for a start, of an event of the same file and of one that every map shares: a lead (ER08 §4.1)
  // that the player's own files bear out (0013 §15.5).
  static constexpr std::uint32_t kStarts = 2000, kStart = 0, kStartShared = 6;

  static bool is_start(const Script::Step& s) noexcept {
    return s.bank == kStarts && (s.kind == kStart || s.kind == kStartShared);
  }

  void run(const Script& in, const Script::Event& e, std::uint32_t slot, little::Bytes given, std::uint32_t depth) {
    const auto steps = in.steps_of(e);
    const auto handed = in.puts_of(e);
    if (depth >= max_depth_ || !work_.spend(steps.size() + handed.size())) {
      out_.cut_short = true;
      return;
    }
    ++out_.runs;
    const auto looked_at = [this](const Script::Step& s) { return is_start(s) || reader_.reads(s); };
    std::multimap<std::uint32_t, const Script::Put*> puts;
    for (const Script::Put& p : handed) {
      if (looked_at(steps[p.step])) puts.emplace(p.step, &p);
    }
    typename Reader::Run reading(reader_, e, slot);
    std::vector<std::byte> own;
    for (std::size_t i = 0; i < steps.size(); ++i) {
      Script::Step s = steps[i];
      if (!looked_at(s)) continue;
      if (!work_.spend(s.numbers.size() / 64)) return;  // the few that the game's own steps have cost nothing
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
      } else {
        reading.step(s, i);
      }
    }
    reading.end();
  }

  void start(const Script& in, const Script::Step& s, std::uint32_t depth) {
    if (s.numbers.size() < 8) {
      ++out_.odd;
      return;
    }
    const Script* const where = s.kind == kStartShared ? shared_ : &in;
    const Script::Event* const e = where != nullptr ? where->find(little::u32(s.numbers, 4)) : nullptr;
    if (e == nullptr) {
      ++out_.lost;
      return;
    }
    const std::vector<std::byte> given(s.numbers.begin() + 8, s.numbers.end());
    run(*where, *e, little::u32(s.numbers, 0), given, depth + 1);
  }

  const Script& script_;
  const Script* shared_;
  std::uint32_t max_depth_;
  Work& work_;
  Reader& reader_;
  Walked& out_;
};

}  // namespace en::dk
