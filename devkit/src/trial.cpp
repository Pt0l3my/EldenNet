#include "en/dk/trial.hpp"

#include <algorithm>
#include <array>
#include <numeric>
#include <utility>

#include "bignum.hpp"
#include "en/dk/index.hpp"

namespace en::dk {
namespace {

using Bytes = std::span<const std::byte>;
using Number = big::Limbs<kTrialBytes / 8>;

constexpr unsigned kMostRepeats = 12;
constexpr std::uint64_t kStopEvery = 1u << 12;  // windows between two looks at the stop token

// The odd primes below 256 in products below 2^32, so that a remainder by all of them is a few by constants.
constexpr std::array<std::uint32_t, 12> kProducts = {
    3u * 5 * 7 * 11 * 13 * 17 * 19 * 23 * 29,
    31u * 37 * 41 * 43 * 47,
    53u * 59 * 61 * 67 * 71,
    73u * 79 * 83 * 89 * 97,
    101u * 103 * 107 * 109,
    113u * 127 * 131 * 137,
    139u * 149 * 151 * 157,
    163u * 167 * 173 * 179,
    181u * 191 * 193 * 197,
    199u * 211 * 223 * 227,
    229u * 233 * 239 * 241,
    251u,
};

template <std::size_t P>
std::uint32_t remainder(const Number& n) noexcept {
  constexpr std::uint64_t m = kProducts[P];
  std::uint64_t r = 0;
  for (std::size_t i = n.size(); i-- != 0;) {
    r = ((r << 32) | (n[i] >> 32)) % m;
    r = ((r << 32) | (n[i] & 0xffffffffu)) % m;
  }
  return static_cast<std::uint32_t>(r);
}

template <std::size_t... P>
bool coprime(const Number& n, std::index_sequence<P...>) noexcept {
  return ((std::gcd(remainder<P>(n), kProducts[P]) == 1) && ...);
}

// How often each byte value stands in a window that moves a byte at a time, and how many stand too often.
class Repeats {
 public:
  void add(std::byte b) noexcept { often_ += ++count_[std::to_integer<unsigned>(b)] == kMostRepeats + 1 ? 1u : 0u; }
  void drop(std::byte b) noexcept { often_ -= count_[std::to_integer<unsigned>(b)]-- == kMostRepeats + 1 ? 1u : 0u; }
  [[nodiscard]] bool varied() const noexcept { return often_ == 0; }

 private:
  std::array<std::uint16_t, 256> count_{};
  unsigned often_ = 0;
};

// The first of the exponents with which n opens the block to a number whose first byte is zero, in one chain of
// squarings; `also` holds the others. All as bits 0 to 4, in the order of kExponents.
constexpr std::array<std::uint32_t, 5> kExponents = {3, 5, 17, 257, 65537};
unsigned opens_with(const Number& n, const Number& block) noexcept {
  if (big::at_least(block, n)) return 0;
  const std::uint64_t inverse = big::negative_inverse(n[0]);
  Number square;
  big::square_of_r_fast(square, n, inverse);
  Number x;
  big::montgomery(x, block, square, n, inverse);
  Number one{};
  one[0] = 1;
  Number power = x;
  unsigned found = 0;
  unsigned which = 0;
  for (unsigned squared = 1; squared <= 16; ++squared) {
    big::montgomery(power, power, power, n, inverse);
    if ((squared & (squared - 1)) != 0) continue;  // the exponents are 2^1, 2^2, 2^4, 2^8 and 2^16, plus one
    Number result;
    big::montgomery(result, power, x, n, inverse);
    big::montgomery(result, result, one, n, inverse);
    if (result.back() >> 56 == 0) found |= 1u << which;
    ++which;
  }
  return found;
}

}  // namespace

TrialResult try_windows(Bytes file, std::uint64_t begin, std::uint64_t end, Bytes index,
                        std::optional<NumberOrder> only, StopToken stop) {
  TrialResult out;
  if (file.size() < kTrialBytes || index.size() < kTrialBytes) return out;
  end = std::min<std::uint64_t>(end, file.size() - kTrialBytes + 1);
  if (begin >= end) return out;
  Number block;
  big::from_big_endian(block, index.first(kTrialBytes));

  Repeats repeats;
  const std::size_t from = static_cast<std::size_t>(begin);
  for (std::size_t i = 0; i < kTrialBytes; ++i) repeats.add(file[from + i]);
  for (std::size_t at = from; at < static_cast<std::size_t>(end); ++at) {
    if (at != from) {
      repeats.drop(file[at - 1]);
      repeats.add(file[at + kTrialBytes - 1]);
    }
    if ((at - from) % kStopEvery == 0 && stop.stop()) {
      out.stopped = true;
      break;
    }
    ++out.counts.windows;
    const Bytes window = file.subspan(at, kTrialBytes);
    const unsigned first = std::to_integer<unsigned>(window.front());
    const unsigned last = std::to_integer<unsigned>(window.back());
    for (const NumberOrder order : {NumberOrder::Big, NumberOrder::Little}) {
      if (only && *only != order) continue;
      const unsigned high = order == NumberOrder::Big ? first : last;
      const unsigned low = order == NumberOrder::Big ? last : first;
      if (high < 0x80 || (low & 1) == 0) continue;
      ++out.counts.shaped;
      if (!repeats.varied()) continue;
      ++out.counts.varied;
      Number n;
      if (order == NumberOrder::Big) {
        big::from_big_endian(n, window);
      } else {
        big::from_little_endian(n, window);
      }
      if (!coprime(n, std::make_index_sequence<kProducts.size()>{})) continue;
      ++out.counts.coprime;
      const unsigned found = opens_with(n, block);
      if (found == 0) continue;
      ++out.counts.chance;
      for (std::size_t e = 0; e < kExponents.size(); ++e) {
        if (((found >> e) & 1) == 0) continue;
        const TrialHit hit{at, order, kExponents[e]};
        const auto key = key_of(file, hit);
        if (key && opens_start(*key, index)) out.hits.push_back(hit);
      }
    }
  }
  return out;
}

proto::Expected<PublicKey, Fault> key_of(Bytes file, const TrialHit& hit) noexcept {
  if (hit.at > file.size() || file.size() - hit.at < kTrialBytes) {
    return proto::Unexpected{Fault{FaultKind::NotFound, 0, 0, 0}};
  }
  const Bytes window = file.subspan(static_cast<std::size_t>(hit.at), kTrialBytes);
  std::array<std::byte, kTrialBytes> modulus;
  std::copy(window.begin(), window.end(), modulus.begin());
  if (hit.order == NumberOrder::Little) std::reverse(modulus.begin(), modulus.end());
  auto key = PublicKey::make(modulus, hit.exponent);
  big::wipe(modulus.data(), modulus.size());
  return key;
}

}  // namespace en::dk
