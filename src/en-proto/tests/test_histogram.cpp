// C13's histogram of times in µs, and the figures System › Performance gives from it (histogram.hpp).
#include <doctest.h>

#include <cstddef>
#include <cstdint>

#include "en/proto/histogram.hpp"

using namespace en::proto;

TEST_CASE("the C13 histogram: four buckets an octave, percentiles as bucket bounds") {
  std::size_t last = 0;
  for (std::uint64_t us = 0; us < 200'000; us += 7) {
    const std::size_t b = Histogram::bucket_of(us);
    CHECK(b >= last);
    CHECK(Histogram::upper_of(b) >= us);
    last = b;
  }
  CHECK(Histogram::bucket_of(3) == 3);
  CHECK(Histogram::bucket_of(4) == 4);
  CHECK(Histogram::bucket_of(1u << 30) == Histogram::kBuckets - 1);
  Histogram h;
  for (int i = 0; i < 990; ++i) h.record(100);
  for (int i = 0; i < 10; ++i) h.record(5'000);
  CHECK(h.count() == 1000);
  CHECK(h.percentile_us(500) >= 100);
  CHECK(h.percentile_us(500) < 128);
  CHECK(h.percentile_us(990) < 128);
  CHECK(h.percentile_us(999) >= 5'000);
  CHECK(h.max_us() == 5'000);
}

TEST_CASE("System › Performance's figures from the C13 histogram: none before a step, a p99 never below the truth") {
  Histogram h;
  CHECK(step_times(h) == StepTimes{});
  // 990 steps of 200 µs and 10 of 3 ms: the mean exact, the p99 the 200 µs bucket's upper bound (up to a fifth high,
  // never low), the longest exact.
  for (int i = 0; i < 990; ++i) h.record(200);
  for (int i = 0; i < 10; ++i) h.record(3'000);
  const StepTimes t = step_times(h);
  CHECK(t.steps == 1000);
  CHECK(t.sum_us == 990 * 200 + 10 * 3'000);
  CHECK(t.p99_us >= 200);
  CHECK(t.p99_us <= 240);
  CHECK(t.p99_us == Histogram::upper_of(Histogram::bucket_of(200)));
  CHECK(t.max_us == 3'000);
  // One step alone: its p99 is that step, capped by the longest.
  Histogram one;
  one.record(130);
  CHECK(step_times(one).p99_us == 130);
  CHECK(step_times(one).steps == 1);
}
