#pragma once
// What has to be so for a step of an event to be reached: the ways that lead there, each with the flags it needs set or
// clear. Kept small: ways that ask for more than another one does fall away, and past a limit only what every way needs
// is kept.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace en::dk {

struct Need {
  std::uint32_t flag = 0;
  bool set = false;
  bool past = false;  // the event has waited since, so the flag may be otherwise by now
  bool again = false; // Ways::after: that it was otherwise later on, beside what was needed first
  friend bool operator==(const Need&, const Need&) = default;
};
[[nodiscard]] inline bool same(const Need& a, const Need& b) noexcept {
  return a.flag == b.flag && a.set == b.set && a.again == b.again;
}

class Ways {
 public:
  using Way = std::vector<Need>;  // the lowest flag first, each flag once
  static constexpr std::size_t kMostWays = 16, kMostNeeds = 48;

  [[nodiscard]] static Ways none() { return Ways({}); }
  [[nodiscard]] static Ways free() { return Ways({Way{}}); }  // one way, which needs nothing

  [[nodiscard]] bool any() const noexcept { return !ways_.empty(); }
  [[nodiscard]] bool vague() const noexcept { return vague_; }
  [[nodiscard]] const std::vector<Way>& each() const noexcept { return ways_; }

  void wait();                                    // time passes
  [[nodiscard]] Ways both(const Ways& now) const;  // where one of these leads there, and one of `now` holds as well
  // The same, but what was needed before a wait is needed still, beside what is needed now: for something that hangs on
  // the whole way there, and not on how things stand at its end.
  [[nodiscard]] Ways after(const Ways& now) const;
  void join(const Ways& other);                   // where either does
  friend bool operator==(const Ways&, const Ways&) = default;

 private:
  friend struct Condition;
  explicit Ways(std::vector<Way> ways) : ways_(std::move(ways)) {}
  [[nodiscard]] Ways with(const Ways& now, bool keep) const;
  void settle();

  std::vector<Way> ways_;
  bool vague_ = false;  // there were more than are kept: the one way left has the needs that all of them share
};

// Something that an event asks, or a group of such: the ways in which it may be so, and those in which it may not. By
// itself it is something that isn't a flag's, and either may be.
struct Condition {
  Ways yes = Ways::free(), no = Ways::free();

  [[nodiscard]] static Condition of(std::uint32_t flag, bool set);
  [[nodiscard]] static Condition nothing(bool all);  // a group that nothing is in: all of nothing is so, none of it isn't
  [[nodiscard]] Condition turned() const { return {no, yes}; }
  void add(const Condition& c, bool all);            // to a group that holds when all in it does, or anything
  void meet(const Condition& c) { yes.join(c.yes), no.join(c.no); }  // it is the one or the other
  [[nodiscard]] std::size_t size() const noexcept { return yes.each().size() + no.each().size(); }
};

}  // namespace en::dk
