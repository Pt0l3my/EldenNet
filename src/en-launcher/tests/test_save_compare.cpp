// Whether a save keeps a change of the game's sheets (O268 b), on invented saves: characters' parts of zeros, small
// numbers and words, and one long sealed stretch that begins and ends inside a block.
#include <doctest.h>

#include <random>
#include <vector>

#include "en/launcher/save_compare.hpp"

namespace {

using namespace en::launcher;
using Bytes = std::vector<std::byte>;

void seal(Bytes& save, std::size_t at, std::size_t size, std::uint32_t seed) {
  std::mt19937 any(seed);
  for (std::size_t i = 0; i < size; ++i) save[at + i] = static_cast<std::byte>(any() >> 24);
}

constexpr std::size_t kMiB = 1024 * 1024, kAt = 5 * kMiB + 777, kSize = 2 * kMiB + 1234;

Bytes a_save(std::uint32_t seed = 1) {
  Bytes save(8 * kMiB);
  for (std::size_t i = 0; i < 4 * kMiB; ++i) save[i] = static_cast<std::byte>(i % 7 == 0 ? i / 7 % 90 : 0);
  seal(save, 1 * kMiB, 200 * 1024, 77);  // something packed of a character's, too short to be the sheets
  seal(save, kAt, kSize, seed);
  return save;
}

TEST_CASE("the sealed copy of the sheets is found as the longest stretch that looks like nothing else") {
  const Bytes save = a_save();
  const auto part = find_sealed(save);
  REQUIRE(part.has_value());
  CHECK(part->at >= kAt);
  CHECK(part->at < kAt + kSealedBlock);
  CHECK(part->at + part->size <= kAt + kSize);
  CHECK(part->at + part->size > kAt + kSize - kSealedBlock);
}

TEST_CASE("a save without a long sealed stretch, with two alike, or too large is not told") {
  CHECK_FALSE(find_sealed(Bytes{}).has_value());
  CHECK_FALSE(find_sealed(Bytes(4 * kMiB)).has_value());
  Bytes two(6 * kMiB);
  seal(two, 1 * kMiB, 1 * kMiB, 2);
  CHECK(find_sealed(two).has_value());
  seal(two, 4 * kMiB, 1 * kMiB, 3);
  CHECK_FALSE(find_sealed(two).has_value());
  CHECK(compare_sealed(two, two) == SavesTold::NotTold);
  CHECK(compare_sealed(a_save(), Bytes(8 * kMiB)) == SavesTold::NotTold);
}

TEST_CASE("the same while only the characters' parts differ, not the same once one bit of the copy does") {
  const Bytes before = a_save();
  Bytes after = before;
  CHECK(compare_sealed(before, after) == SavesTold::Same);
  after[100] ^= std::byte{1};
  after[7 * kMiB + 900 * 1024] = std::byte{9};  // beyond the copy
  CHECK(compare_sealed(before, after) == SavesTold::Same);
  for (const std::size_t at : {kAt + kSealedBlock, kAt + kSize / 2, kAt + kSize - 1}) {
    CAPTURE(at);
    Bytes other = after;
    other[at] ^= std::byte{1};
    CHECK(compare_sealed(before, other) == SavesTold::NotTheSame);
  }
  CHECK(compare_sealed(before, a_save(5)) == SavesTold::NotTheSame);  // sealed anew
}

TEST_CASE("three words are all that is ever said of it") {
  CHECK(said(SavesTold::Same) == "the same");
  CHECK(said(SavesTold::NotTheSame) == "not the same");
  CHECK(said(SavesTold::NotTold) == "not told");
}

}  // namespace
