#pragma once
// The allocation watch of en_overlay_tests (alloc_count.cpp): the program's global operator new and delete count what
// the calling thread allocates while the watch is armed, so that a test can assert that a frame of the feed and the
// labels allocates nothing after warm-up (barks.hpp; GraceUI's invariant 10 as EldenNet keeps it on T6).
#include <atomic>
#include <cstdint>

namespace en::overlay::test {

struct AllocWatch {
  static thread_local bool armed;
  static std::atomic<std::uint64_t> news;
};

// Arms the watch for its lifetime and answers the allocations made meanwhile.
class Watching {
 public:
  Watching() noexcept : from_(AllocWatch::news.load()) { AllocWatch::armed = true; }
  ~Watching() { AllocWatch::armed = false; }
  Watching(const Watching&) = delete;
  Watching& operator=(const Watching&) = delete;
  [[nodiscard]] std::uint64_t allocations() const noexcept { return AllocWatch::news.load() - from_; }

 private:
  std::uint64_t from_;
};

}  // namespace en::overlay::test
