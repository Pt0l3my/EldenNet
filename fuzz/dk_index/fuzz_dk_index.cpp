// The devkit's reading of an archive's index (en/dk/index.hpp, archive.hpp): the survey of arbitrary bytes as an index
// in the clear, look-ups and reads in it, and the opening of arbitrary blocks with a key of no one's. The first 8 bytes
// of the input are the .bdt's size.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "en/dk/archive.hpp"
#include "en/dk/index.hpp"

namespace {

// A .bdt of any size, with nothing in it.
class Zeros final : public en::gal::ByteSource {
 public:
  explicit Zeros(std::uint64_t size) noexcept : size_(size) {}
  [[nodiscard]] std::uint64_t size() const noexcept override { return size_; }
  [[nodiscard]] bool read(std::uint64_t offset, std::span<std::byte> dst) const noexcept override {
    if (offset > size_ || dst.size() > size_ - offset) std::abort();  // the reader asks for nothing past the end
    std::fill(dst.begin(), dst.end(), std::byte{0});
    return true;
  }

 private:
  std::uint64_t size_;
};

std::uint64_t number(std::span<const std::byte> b, std::uint64_t at, unsigned n) {
  std::uint64_t v = 0;
  for (unsigned i = n; i-- != 0;) v = (v << 8) | std::to_integer<std::uint64_t>(b[static_cast<std::size_t>(at + i)]);
  return v;
}

void look_up(std::span<const std::byte> plain, std::uint64_t bdt, const en::dk::IndexFacts& facts) {
  const en::gal::SpanSource index(plain);
  const Zeros data(bdt);
  const en::dk::Limits limits{.index = {.max_ranges = 64}, .max_bucket = 64, .max_stored = 1u << 20};
  const auto archive = en::dk::Archive::open(0, index, data, nullptr, limits);
  if (!archive) {
    if (facts.holds() && facts.tail == 0 && facts.salt_length <= 256) std::abort();
    return;
  }
  const auto ask = [&](std::uint64_t hash) {
    const auto e = archive->find(hash);
    if (!e) return e.error().kind;
    if (e->stored() > bdt) std::abort();
    if (const auto got = archive->read(*e); got && got->bytes.size() > e->stored()) std::abort();
    return en::dk::FaultKind::Stopped;  // found
  };
  for (std::uint64_t h = 0; h < archive->buckets() && h < 16; ++h) (void)ask(h);
  // In an index that holds, an entry that is there is never "not found".
  if (!facts.holds() || facts.order != en::dk::ByteOrder::Little) return;
  const std::uint64_t rows = number(plain, 0x14, 4);
  for (std::uint64_t b = 0; b < facts.buckets && b < 16; ++b) {
    const std::uint64_t count = number(plain, rows + 8 * b, 4);
    if (count == 0) continue;
    const std::uint64_t last = number(plain, rows + 8 * b + 4, 4) + 40 * (count - 1);
    if (ask(number(plain, last, 8)) == en::dk::FaultKind::NotFound) std::abort();
  }
}

}  // namespace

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
  look_up(bytes, bdt, f);
  std::array<std::byte, 128> modulus;
  modulus.fill(std::byte{0xff});
  const auto key = en::dk::PublicKey::make(modulus, 3);
  if (!key) std::abort();
  const auto opened = en::dk::open_index(*key, bytes.first(bytes.size() < 512 ? bytes.size() : 512));
  if (opened && opened->bytes().size() % 127 != 0) std::abort();
  return 0;
}
