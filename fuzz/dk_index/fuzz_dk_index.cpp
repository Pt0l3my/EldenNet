// The devkit's reading of an archive's index (en/dk/index.hpp): the survey of arbitrary bytes as an index in the clear,
// and the opening of arbitrary blocks with a key of no one's. The first 8 bytes of the input are the .bdt's size.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/index.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 8) return 0;
  std::uint64_t bdt = 0;
  for (std::size_t i = 0; i < 8; ++i) bdt |= static_cast<std::uint64_t>(data[i]) << (8 * i);
  const auto bytes = std::as_bytes(std::span(data, size)).subspan(8);
  const en::dk::IndexFacts f = en::dk::survey_index(bytes, bdt, {.max_entries = 2000, .max_ranges = 64});
  if (f.in_bucket > f.entries || f.data_in > f.entries || f.same_hash > f.entries || f.data_overlap > f.data_in ||
      f.digest.holds > f.digest.present || f.key.holds > f.key.present || f.key.empty > f.key.ranges ||
      f.buckets_in > f.buckets || (f.holds() && f.entries == 0)) {
    std::abort();
  }
  std::array<std::byte, 128> modulus;
  modulus.fill(std::byte{0xff});
  const auto key = en::dk::PublicKey::make(modulus, 3);
  if (!key) std::abort();
  const auto opened = en::dk::open_index(*key, bytes.first(bytes.size() < 512 ? bytes.size() : 512));
  if (opened && opened->bytes().size() % 127 != 0) std::abort();
  return 0;
}
