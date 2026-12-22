#pragma once
// When a change in a watched folder is acted on (ARCH §11.6): once kQuietMs have passed without another, so that a
// program that writes a file in several steps is read when it has finished, and kMostMs after the first at the latest.
// Pure: the times are the caller's.
#include <algorithm>
#include <cstdint>
#include <optional>

namespace en::shell {

class Settle {
 public:
  static constexpr std::uint64_t kQuietMs = 500;
  static constexpr std::uint64_t kMostMs = 5000;

  void changed(std::uint64_t now) noexcept {
    if (!first_) first_ = now;
    last_ = now;
  }
  // When to act on what has changed; none while nothing has.
  [[nodiscard]] std::optional<std::uint64_t> due() const noexcept {
    if (!first_) return std::nullopt;
    return std::min(last_ + kQuietMs, *first_ + kMostMs);
  }
  // Whether it is time; the changes so far are then taken.
  [[nodiscard]] bool take(std::uint64_t now) noexcept {
    const auto at = due();
    if (!at || now < *at) return false;
    first_.reset();
    return true;
  }

 private:
  std::optional<std::uint64_t> first_;
  std::uint64_t last_ = 0;
};

}  // namespace en::shell
