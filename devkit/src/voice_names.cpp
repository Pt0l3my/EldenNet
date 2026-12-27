#include "en/dk/voice_names.hpp"

#include <algorithm>
#include <utility>

#include "en/dk/sound_bank.hpp"

namespace en::dk {
namespace {

constexpr std::uint32_t kPrime = 16'777'619u;  // FNV's
constexpr std::uint32_t undone() {             // the number that takes a multiplication by it back, modulo 2^32
  std::uint32_t x = kPrime;
  for (int i = 0; i < 5; ++i) x *= 2 - kPrime * x;
  return x;
}
constexpr std::uint32_t kUndone = undone();
static_assert(kPrime * kUndone == 1);

constexpr unsigned char small(char c) {
  return static_cast<unsigned char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
}
constexpr std::uint32_t more(std::uint32_t hash, unsigned char c) { return hash * kPrime ^ c; }

// Whether a hash is one of them, told for nearly all others by a look at one bit.
class Known {
 public:
  explicit Known(std::span<const std::uint32_t> rising) : all_(rising), low_(std::size_t{1} << (kBits - 6)) {
    for (const std::uint32_t h : rising) low_[(h & kLow) >> 6] |= std::uint64_t{1} << (h & 63u);
  }
  [[nodiscard]] bool has(std::uint32_t h) const {
    return (low_[(h & kLow) >> 6] >> (h & 63u) & 1u) != 0 && std::binary_search(all_.begin(), all_.end(), h);
  }

 private:
  static constexpr std::uint32_t kBits = 20, kLow = (1u << kBits) - 1;
  std::span<const std::uint32_t> all_;
  std::vector<std::uint64_t> low_;
};

constexpr std::string_view kLetters = "_0123456789abcdefghijklmnopqrstuvwxyz";
constexpr std::uint32_t kLongest = 4;

struct Endings {
  const Known& known;
  std::uint32_t longest;
  NameEnding best = {};
  std::string now = {};

  void beyond(std::span<const std::uint32_t> names) {
    std::vector<std::uint32_t> next(names.size());
    for (const char c : kLetters) {
      now += c;
      std::uint32_t hits = 0;
      for (std::size_t i = 0; i < names.size(); ++i) {
        next[i] = more(names[i], small(c));
        hits += known.has(next[i]);
      }
      if (hits > best.most) {
        best.second = best.most, best.most = hits, best.letters = now;
      } else {
        best.second = std::max(best.second, hits);
      }
      if (now.size() < longest) beyond(next);
      now.pop_back();
    }
  }
};

}  // namespace

std::uint32_t sound_name_more(std::uint32_t hash, std::string_view letters) noexcept {
  for (const char c : letters) hash = more(hash, small(c));
  return hash;
}

std::uint32_t sound_name_less(std::uint32_t hash, std::string_view letters) noexcept {
  for (auto c = letters.rbegin(); c != letters.rend(); ++c) hash = (hash ^ small(*c)) * kUndone;
  return hash;
}

NameAgreed name_beginning(std::span<const std::uint32_t> events, std::span<const std::string> rests) {
  NameAgreed out;
  if (events.empty() || rests.empty()) return out;
  const std::size_t taken = std::clamp<std::size_t>(kMostNamePairs / events.size(), 1, rests.size());
  std::vector<std::uint32_t> left;
  left.reserve(taken * events.size());
  for (std::size_t i = 0; i < taken; ++i) {
    const std::string& rest = rests[i * rests.size() / taken];
    for (const std::uint32_t e : events) left.push_back(sound_name_less(e, rest));
  }
  std::sort(left.begin(), left.end());
  for (std::size_t i = 0; i < left.size();) {
    std::size_t end = i;
    while (end < left.size() && left[end] == left[i]) ++end;
    const auto n = static_cast<std::uint32_t>(end - i);
    if (n > out.most) {
      out.second = out.most, out.most = n, out.hash = left[i];
    } else {
      out.second = std::max(out.second, n);
    }
    i = end;
  }
  return out;
}

NameEnding name_ending(std::span<const std::uint32_t> events, std::span<const std::uint32_t> names, std::uint32_t longest) {
  const Known known(events);
  Endings look{known, std::min(longest, kLongest)};
  if (look.longest > 0 && !names.empty()) look.beyond(names);
  return std::move(look.best);
}

std::vector<std::uint64_t> named_numbers(std::span<const std::uint32_t> events, std::string_view beginning,
                                         std::uint32_t first, std::uint32_t digits) {
  const Known known(events);
  std::vector<std::uint64_t> out;
  const auto beyond = [&](const auto& self, std::uint32_t hash, std::uint64_t number, std::uint32_t more_digits) -> void {
    if (more_digits == 0) {
      if (known.has(hash)) out.push_back(number);
      return;
    }
    for (unsigned d = 0; d < 10; ++d) {
      self(self, more(hash, static_cast<unsigned char>('0' + d)), number * 10 + d, more_digits - 1);
    }
  };
  beyond(beyond, sound_name_more(sound_name_hash(beginning), std::to_string(first)), first, std::min(digits, 7u));
  return out;
}

std::vector<std::uint64_t> numbers_of_name(std::uint32_t name, std::uint32_t beginning, std::uint32_t digits) {
  digits = std::min(digits, 10u);
  const std::uint32_t before = digits / 2, after = digits - before;
  std::string letters;
  const auto each = [&letters](std::uint32_t length, const auto& take) {
    std::uint32_t end = 1;
    for (std::uint32_t i = 0; i < length; ++i) end *= 10;
    letters.resize(length);
    for (std::uint32_t n = 0; n < end; ++n) {
      std::uint32_t left = n;
      for (std::uint32_t i = length; i-- > 0; left /= 10) letters[i] = static_cast<char>('0' + left % 10);
      take(n);
    }
  };
  std::vector<std::pair<std::uint32_t, std::uint32_t>> begun;  // the hash with the first half of the digits, and these
  each(before, [&](std::uint32_t n) {
    if (digits == 10 && letters[0] == '0') return;
    begun.emplace_back(sound_name_more(beginning, letters), n);
  });
  std::sort(begun.begin(), begun.end());
  std::vector<std::uint64_t> out;
  std::uint64_t tens = 1;
  for (std::uint32_t i = 0; i < after; ++i) tens *= 10;
  each(after, [&](std::uint32_t n) {
    const std::uint32_t middle = sound_name_less(name, letters);
    auto at = std::lower_bound(begun.begin(), begun.end(), std::pair(middle, 0u));
    for (; at != begun.end() && at->first == middle; ++at) out.push_back(at->second * tens + n);
  });
  std::sort(out.begin(), out.end());
  return out;
}

}  // namespace en::dk
