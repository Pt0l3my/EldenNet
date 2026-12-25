#pragma once
// Latest<T> (ARCH §1.3, C3): a triple buffer of a trivially copyable value between one writer and one reader. The writer
// publishes whole values and never waits; the reader takes the newest one published since its last take, by a copy
// (take) or where it lies (newest: the reader's own until its next call). Nothing is allocated and nothing waits, so
// either side may be the game thread or the present thread.
#include <array>
#include <atomic>
#include <cstdint>
#include <type_traits>

namespace en::proto {

template <class T>
class Latest {
  static_assert(std::is_trivially_copyable_v<T>, "copied whole, on a thread that never allocates");

 public:
  // The writer's: `v` copied into the writer's own slot, which is then swapped with the middle one, marked new.
  void publish(const T& v) noexcept {
    slots_[back_] = v;
    hand_over();
  }
  // The writer's: the slot the next publish hands over, to be filled where it lies (it holds an older value), then
  // hand_over.
  [[nodiscard]] T& next() noexcept { return slots_[back_]; }
  void hand_over() noexcept {
    back_ = static_cast<std::uint8_t>(middle_.exchange(static_cast<std::uint8_t>(back_ | kNew),
                                                        std::memory_order_acq_rel) &
                                      kIndex);
    published_.fetch_add(1, std::memory_order_relaxed);
  }
  // The reader's: the newest value published since the last take, into `out`; false when none is new.
  bool take(T& out) noexcept {
    if (!turn()) return false;
    out = slots_[front_];
    return true;
  }
  // The reader's: the newest value published, where it lies; null before the first. The reader's until its next call.
  [[nodiscard]] const T* newest() noexcept {
    if (turn()) any_ = true;
    return any_ ? &slots_[front_] : nullptr;
  }
  [[nodiscard]] std::uint64_t published() const noexcept { return published_.load(std::memory_order_relaxed); }

 private:
  bool turn() noexcept {
    if ((middle_.load(std::memory_order_acquire) & kNew) == 0) return false;
    front_ = static_cast<std::uint8_t>(middle_.exchange(front_, std::memory_order_acq_rel) & kIndex);
    return true;
  }
  static constexpr std::uint8_t kIndex = 3;
  static constexpr std::uint8_t kNew = 4;
  std::array<T, 3> slots_{};
  std::atomic<std::uint8_t> middle_{1};
  std::uint8_t back_ = 0;   // the writer's
  std::uint8_t front_ = 2;  // the reader's
  bool any_ = false;        // the reader's: newest() has had one
  std::atomic<std::uint64_t> published_{0};
};

}  // namespace en::proto
