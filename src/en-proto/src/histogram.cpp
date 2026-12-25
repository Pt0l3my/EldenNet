// histogram.cpp: C13's histogram (histogram.hpp).
#include "en/proto/histogram.hpp"

#include <algorithm>
#include <bit>
#include <limits>

namespace en::proto {

std::size_t Histogram::bucket_of(std::uint64_t us) noexcept {
  if (us < 4) return static_cast<std::size_t>(us);
  const auto octave = static_cast<std::size_t>(std::bit_width(us) - 1);  // us in [2^octave, 2^(octave+1)), octave >= 2
  const auto sub = static_cast<std::size_t>((us >> (octave - 2)) & 3u);
  return std::min<std::size_t>(4 * (octave - 1) + sub, kBuckets - 1);
}

std::uint64_t Histogram::upper_of(std::size_t bucket) noexcept {
  if (bucket >= kBuckets - 1) return std::numeric_limits<std::uint64_t>::max();
  // The largest value whose bucket is `bucket`: found by the smallest one past it, less one.
  std::uint64_t lo = 0;
  std::uint64_t hi = std::uint64_t{1} << 40;
  while (lo < hi) {
    const std::uint64_t mid = lo + (hi - lo) / 2;
    if (bucket_of(mid) <= bucket) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return lo - 1;
}

void Histogram::record(std::uint64_t us) noexcept {
  std::atomic<std::uint32_t>& b = buckets_[bucket_of(us)];
  if (b.load(std::memory_order_relaxed) != std::numeric_limits<std::uint32_t>::max()) {
    b.fetch_add(1, std::memory_order_relaxed);
  }
  sum_.fetch_add(us, std::memory_order_relaxed);
  std::uint64_t m = max_.load(std::memory_order_relaxed);
  while (us > m && !max_.compare_exchange_weak(m, us, std::memory_order_relaxed)) {
  }
}

std::uint32_t Histogram::in_bucket(std::size_t bucket) const noexcept {
  return bucket < kBuckets ? buckets_[bucket].load(std::memory_order_relaxed) : 0;
}

std::uint64_t Histogram::count() const noexcept {
  std::uint64_t n = 0;
  for (const auto& b : buckets_) n += b.load(std::memory_order_relaxed);
  return n;
}

StepTimes step_times(const Histogram& h) noexcept {
  StepTimes t;
  t.steps = h.count();
  if (t.steps == 0) return t;
  t.sum_us = h.sum_us();
  t.p99_us = h.percentile_us(990);
  t.max_us = h.max_us();
  return t;
}

std::uint64_t Histogram::percentile_us(std::uint32_t permille) const noexcept {
  const std::uint64_t n = count();
  if (n == 0) return 0;
  const std::uint64_t want = (n * std::min<std::uint32_t>(permille, 1000) + 999) / 1000;
  std::uint64_t seen = 0;
  for (std::size_t i = 0; i < kBuckets; ++i) {
    seen += buckets_[i].load(std::memory_order_relaxed);
    if (seen >= want && seen > 0) return std::min(upper_of(i), max_us());
  }
  return max_us();
}

}  // namespace en::proto
