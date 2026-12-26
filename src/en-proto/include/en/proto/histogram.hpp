#pragma once
// C13's fixed 64-bucket histogram of times in µs, for the reader's steps, the core's and the frames EldenNet draws in
// (perf.hpp). Its counts are atomics, written by one thread and read by any. Nothing allocates.
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "en/proto/perf.hpp"

namespace en::proto {

// C13's histogram: buckets 0 to 3 hold 0 to 3 µs, then four buckets an octave (4 to 4.99 µs, 5 to 5.99, ...), the last
// open-ended (from about 115 ms).
class Histogram {
 public:
  static constexpr std::size_t kBuckets = 64;
  [[nodiscard]] static std::size_t bucket_of(std::uint64_t us) noexcept;
  [[nodiscard]] static std::uint64_t upper_of(std::size_t bucket) noexcept;

  void record(std::uint64_t us) noexcept;
  [[nodiscard]] std::uint64_t count() const noexcept;
  // The upper bound of the bucket holding the `permille`-th value (990 for p99), 0 with no values.
  [[nodiscard]] std::uint64_t percentile_us(std::uint32_t permille) const noexcept;
  [[nodiscard]] std::uint64_t max_us() const noexcept { return max_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint64_t sum_us() const noexcept { return sum_.load(std::memory_order_relaxed); }
  [[nodiscard]] std::uint32_t in_bucket(std::size_t bucket) const noexcept;

 private:
  std::array<std::atomic<std::uint32_t>, kBuckets> buckets_{};
  std::atomic<std::uint64_t> max_{0};
  std::atomic<std::uint64_t> sum_{0};
};

// A histogram's figures as System › Performance gives them (en-proto's perf.hpp): its count, sum, 99th percentile (its
// bucket's upper bound, at most the longest) and longest. Read while another thread records: each figure is its own
// relaxed load, so they may differ by the steps recorded meanwhile.
[[nodiscard]] StepTimes step_times(const Histogram& h) noexcept;

}  // namespace en::proto
