#pragma once
// Works out the words of a talk script (en/dk/talk.hpp): a string of bytes, each of which puts a value on a pile or
// works with those on it. What asks for a flag becomes a condition (ways.hpp), plain numbers are worked out, and all
// else is something that isn't known.
//
// What each byte does is a lead: words that leave anything but one value on the pile, or take one that isn't there, are
// counted by whoever asks.
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "en/dk/next_lines.hpp"
#include "ways.hpp"

namespace en::dk {

// Why words came to something that isn't known: how a run halts at it (en/dk/next_lines.hpp).
struct Lack {
  TalkHalt why = TalkHalt::Unclear;
  std::int64_t asks = 0;
};
struct Unknown {
  std::int64_t question = 0;  // what asked the game for it, by its number, when nothing was reckoned with it since
  std::uint64_t given = 0;    // and the numbers it was asked with, mixed into one
  friend bool operator==(const Unknown&, const Unknown&) = default;
};
// How a machine that was called stands: back with a number, or still at it. Words that go every way that may be have the
// ways to each number here, and to one that isn't known; and then it may as well be still at it.
struct CameBack {
  enum class Is : std::uint8_t {
    Either,
    Out,    // it is still at it: then it is no number at all, neither equal to one nor above or below. A lead
    Untold  // it is back, with a number that isn't known
  };
  std::map<std::int64_t, Ways> with;
  Ways other = Ways::none();
  Is is = Is::Either;
};
// What stands for "still at it" in the words: a machine's stand is held against it.
struct StillAtIt {
  friend bool operator==(const StillAtIt&, const StillAtIt&) = default;
};
// How long something has lasted, by a clock that goes on while the script waits.
struct Clock {
  double now = 0;
  double each_second = 1;  // how far it goes in one
  friend bool operator==(const Clock&, const Clock&) = default;
};
// A number is whole where it can be: a double is one with a part behind the point.
using Value = std::variant<Unknown, std::int64_t, double, Clock, Condition, CameBack, StillAtIt>;

// What words ask, and what the answer is held against (en/dk/next_lines.hpp has the ways of it).
struct TalkHeld {
  std::int64_t question = 0;
  std::uint32_t flag = 0;  // of the question for one, where its number is known
  TalkHow how = TalkHow::Bare;
  std::optional<double> with;  // none: a number that isn't known, such as one that the machine is handed
  bool either = false;  // another that stands with it may be so instead: where the words mix "and" and "or", a hint
  friend bool operator==(const TalkHeld&, const TalkHeld&) = default;
};

// What is known of the game while one way through a script is run (en/dk/next_lines.hpp). Without it a flag is a
// condition, and all else that is asked isn't known.
struct TalkKnown {
  // Something that isn't known and that words hang on: what was asked, and how it is held against what. Question 0: it came
  // from words that can't be read, or was reckoned with.
  struct Open {
    std::int64_t question = 0;
    std::uint64_t given = 0;
    TalkHow how = TalkHow::Bare;
    std::optional<double> with;
  };
  struct Answer {
    std::optional<std::int64_t> with;
    TalkHalt lacks = TalkHalt::Asks;  // where there is none
    bool once = false;                // what the player does: it answers but one of the script's steps
  };
  std::function<std::optional<bool>(std::uint32_t flag)> flag;
  std::function<Answer(std::int64_t question, std::span<const std::int64_t> given)> other;  // the last number first, 0 for one not known
  std::function<std::optional<Clock>(std::int64_t question)> clock;
  std::function<std::optional<double>(std::size_t turn)> part;  // of the numbers handed: one with a part behind the point
  // For one that goes every way that may be: what stands for it. A flag that isn't known then stands for itself.
  std::function<Condition(const Open&)> open;
};

// A value that words kept for others, with what the words that it came from had asked.
struct Kept {
  Value value;
  bool there = false;
  std::optional<Lack> lacks;
  std::set<std::int64_t> once;
  std::vector<TalkHeld> held;
  bool so = false;  // it says whether something is so
};
using KeptPlaces = std::array<Kept, 8>;

class TalkWords {
 public:
  using Given = std::vector<std::optional<std::int64_t>>;  // the numbers that a machine is handed, where they are known

  // The values kept are these words' own, or else in `places`, for those that are worked out after them.
  explicit TalkWords(const Given& given, const TalkKnown* known = nullptr, KeptPlaces* places = nullptr)
      : given_(given), known_(known), places_(places) {}

  // None when the words don't come out: a byte that isn't known, or a pile that doesn't fit.
  [[nodiscard]] std::optional<Value> work_out(std::span<const std::byte> words);
  // The machine that was called, from here on: how it stands, that it is still at it, and that it is back with a number.
  void came_back(CameBack back) { back_ = std::move(back); }
  void still_out() { back_ = CameBack{{}, Ways::none(), CameBack::Is::Out}; }
  void came_back_with(std::optional<std::int64_t> number) {
    back_ = number ? Value{*number} : Value{CameBack{{}, Ways::none(), CameBack::Is::Untold}};
  }
  // so(), for the last words: and where they ask what a machine that is still out came back with, `lacks` tells it.
  [[nodiscard]] Condition holds(const Value& v);

  [[nodiscard]] static Condition so(const Value& v);  // whether it counts as true
  [[nodiscard]] static std::optional<std::int64_t> number(const Value& v);

  std::vector<std::uint32_t> asked;  // the flags asked so far, as they came
  std::uint8_t stopped = 0;          // the byte at which words that don't come out stop
  // Of the last words alone: why something in them isn't known, a question before all else; and what they asked that is
  // answered once.
  std::optional<Lack> lacks;
  std::set<std::int64_t> once;
  // What asks the game something else with numbers, by its own number, and each of these: to find out how a flag is
  // asked for should it be otherwise.
  std::vector<std::pair<std::int64_t, std::int64_t>> others;
  std::vector<std::uint32_t> counted;  // of those, the flags at which a number of so many bits begins: a lead
  std::vector<std::pair<std::int64_t, std::uint32_t>> questions;    // all else that is asked, and with how many numbers
  // A question, and a number that its answer is held against; none for one with a part behind the point.
  std::vector<std::pair<std::int64_t, std::optional<std::int64_t>>> compared;
  std::vector<TalkHeld> held;  // all that is asked, in its order; kept only where nothing is known of the game
  static constexpr std::int64_t kAsksCalled = -1;
  bool tells_called = false;   // `held` tells also of how the machine called stands, as if it were a question of this number
  std::vector<double> later;   // seconds until a clock that was held against a number comes to it

 private:
  struct Pile;
  void note(const Value& what, const Value& with);  // for `compared` and `later`
  void hold_against(std::uint8_t how, const Value& a, std::size_t from_a, bool so_a, const Value& b, std::size_t from_b,
                    bool so_b);                     // for `held`
  void lack(std::uint8_t byte);                     // that put something not known on the pile
  Value cleared(Value v, std::uint8_t byte);        // of what this byte worked out: a lack of its own is told
  Value opened(Value v, std::uint8_t how, const Value& a, const Value& b) const;  // of a held against b
  [[nodiscard]] KeptPlaces& places() noexcept { return places_ != nullptr ? *places_ : own_; }

  const Given& given_;
  const TalkKnown* known_;
  KeptPlaces* places_;
  KeptPlaces own_;
  std::optional<Value> back_;
};

}  // namespace en::dk
