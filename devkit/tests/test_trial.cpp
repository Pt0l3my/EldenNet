#include <doctest.h>

#include <algorithm>

#include "en/dk/index.hpp"
#include "en/dk/trial.hpp"
#include "invented.hpp"

using en::dk::NumberOrder;
using en::dk::try_windows;
using en::dk::TrialHit;
using en::dk::TrialResult;
using invented::Bytes;

namespace {

Bytes index_of(const invented::Pair& pair, invented::Rng& rng) {
  return pair.close_all(invented::write(invented::spec(rng, 10, 3)).plain);
}

}  // namespace

TEST_CASE("trial: a key written plainly is found in either byte order, with each exponent, at an odd place") {
  invented::Rng rng(30);
  for (const std::uint32_t e : {3u, 5u, 17u, 257u, 65537u}) {
    const invented::Pair pair(rng, e);
    const Bytes index = index_of(pair, rng);
    for (const NumberOrder order : {NumberOrder::Big, NumberOrder::Little}) {
      CAPTURE(e);
      CAPTURE(static_cast<int>(order));
      Bytes file = invented::random_bytes(rng, 3000);
      Bytes n = pair.modulus();
      if (order == NumberOrder::Little) std::reverse(n.begin(), n.end());
      std::copy(n.begin(), n.end(), file.begin() + 1235);
      const TrialResult r = try_windows(file, 0, file.size(), index);
      REQUIRE(r.hits.size() == 1);
      CHECK(r.hits[0] == TrialHit{1235, order, e});
      CHECK_FALSE(r.stopped);
      CHECK(r.counts.windows == 3000 - 256 + 1);
      CHECK(r.counts.shaped >= r.counts.varied);
      CHECK(r.counts.varied >= r.counts.coprime);
      CHECK(r.counts.coprime >= r.counts.chance);
      const auto key = en::dk::key_of(file, r.hits[0]);
      REQUIRE(key);
      CHECK(key->same_as(pair.key()));
      // One order only: the other finds nothing.
      const NumberOrder other = order == NumberOrder::Big ? NumberOrder::Little : NumberOrder::Big;
      CHECK(try_windows(file, 0, file.size(), index, other).hits.empty());
      CHECK(try_windows(file, 0, file.size(), index, order).hits.size() == 1);
    }
  }
}

TEST_CASE("trial: ranges meet without a gap or a place tried twice") {
  invented::Rng rng(31);
  const invented::Pair pair(rng, 65537);
  const Bytes index = index_of(pair, rng);
  Bytes file = invented::random_bytes(rng, 2000);
  const Bytes n = pair.modulus();
  std::copy(n.begin(), n.end(), file.begin() + 700);
  const TrialResult whole = try_windows(file, 0, file.size(), index);
  for (const std::uint64_t middle : {std::uint64_t{699}, std::uint64_t{700}, std::uint64_t{701}, std::uint64_t{1000}}) {
    TrialResult first = try_windows(file, 0, middle, index);
    const TrialResult second = try_windows(file, middle, file.size(), index);
    CHECK(first.hits.size() + second.hits.size() == 1);
    first.counts += second.counts;
    CHECK(first.counts == whole.counts);
  }
}

TEST_CASE("trial: what cannot be a key is not tried, and small files and stops are no trouble") {
  invented::Rng rng(32);
  const invented::Pair pair(rng, 65537);
  const Bytes index = index_of(pair, rng);
  // A table of small numbers, as programs hold many: shaped here and there, never varied.
  Bytes table(5000);
  for (std::size_t i = 0; i < table.size(); ++i) table[i] = static_cast<std::byte>(i % 4 == 0 ? 0x81 : 0);
  const TrialResult r = try_windows(table, 0, table.size(), index);
  CHECK(r.counts.varied == 0);
  CHECK(r.counts.coprime == 0);
  CHECK(try_windows(Bytes(255), 0, 255, index).counts.windows == 0);
  CHECK(try_windows(Bytes(256), 0, 256, index).counts.windows == 1);
  CHECK(try_windows(table, 0, 100, Bytes(10)).counts.windows == 0);
  CHECK(try_windows(table, 6000, 7000, index).counts.windows == 0);
  const en::dk::StopToken stop([](const void*) noexcept { return true; }, nullptr);
  CHECK(try_windows(table, 0, table.size(), index, {}, stop).stopped);
  CHECK(en::dk::key_of(table, TrialHit{4800, NumberOrder::Big, 3}).error().kind == en::dk::FaultKind::NotFound);
}
