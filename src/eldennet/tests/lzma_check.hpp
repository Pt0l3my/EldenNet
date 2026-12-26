#pragma once
// An LZMA decoder for the tests and the fuzzer alone, written from the specification's own order of things: slow, plain,
// and strict. What it can't read, or what reaches back past the start, is nothing.
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace en::shell::check {

struct Lzma {
  using Prob = std::uint16_t;
  std::span<const std::uint8_t> in;
  std::size_t at = 0;
  std::uint32_t range = 0xFFFFFFFFu, code = 0;
  bool ok = true;

  std::uint8_t byte() {
    if (at >= in.size()) return ok = false, std::uint8_t{0};
    return in[at++];
  }
  void normal() {
    if (range < (1u << 24)) {
      range <<= 8;
      code = code << 8 | byte();
    }
  }
  std::uint32_t bit(Prob& p) {
    normal();
    const std::uint32_t bound = (range >> 11) * p;
    if (code < bound) {
      range = bound;
      p = static_cast<Prob>(p + ((2048u - p) >> 5));
      return 0;
    }
    range -= bound;
    code -= bound;
    p = static_cast<Prob>(p - (p >> 5));
    return 1;
  }
  std::uint32_t direct(int bits) {
    std::uint32_t v = 0;
    while (bits-- > 0) {
      normal();
      range >>= 1;
      const std::uint32_t b = code >= range ? 1 : 0;
      if (b != 0) code -= range;
      v = v << 1 | b;
    }
    return v;
  }
  std::uint32_t tree(Prob* p, int bits) {
    std::uint32_t m = 1;
    for (int i = 0; i < bits; ++i) m = m << 1 | bit(p[m]);
    return m - (1u << bits);
  }
  std::uint32_t reverse(Prob* p, int bits) {
    std::uint32_t m = 1, v = 0;
    for (int i = 0; i < bits; ++i) {
      const std::uint32_t b = bit(p[m]);
      m = m << 1 | b;
      v |= b << i;
    }
    return v;
  }
};

struct Length {
  std::array<Lzma::Prob, 2> choice{1024, 1024};
  std::array<std::array<Lzma::Prob, 8>, 16> low, mid;
  std::array<Lzma::Prob, 256> high;
  Length() {
    for (auto& a : low) a.fill(1024);
    for (auto& a : mid) a.fill(1024);
    high.fill(1024);
  }
  std::uint32_t read(Lzma& r, std::uint32_t ps) {
    if (r.bit(choice[0]) == 0) return r.tree(low[ps].data(), 3);
    if (r.bit(choice[1]) == 0) return 8 + r.tree(mid[ps].data(), 3);
    return 16 + r.tree(high.data(), 8);
  }
};

// The `size` bytes that a stream with these five property bytes holds; nothing when it isn't one, or has bytes left
// over.
inline std::optional<std::vector<std::uint8_t>> unlzma(std::span<const std::uint8_t, 5> props,
                                                       std::span<const std::uint8_t> packed, std::uint64_t size) {
  std::uint32_t d = props[0];
  if (d >= 9 * 5 * 5) return std::nullopt;
  const std::uint32_t lc = d % 9;
  d /= 9;
  const std::uint32_t lp = d % 5, pb = d / 5;
  std::uint32_t dict = 0;
  for (std::size_t i = 0; i < 4; ++i) dict |= std::uint32_t{props[i + 1]} << (8 * i);
  Lzma r{packed};
  if (r.byte() != 0) return std::nullopt;
  for (int i = 0; i < 4; ++i) r.code = r.code << 8 | r.byte();
  std::vector<std::uint8_t> out;
  std::vector<Lzma::Prob> literal(std::size_t{0x300} << (lc + lp), 1024);
  std::array<std::array<Lzma::Prob, 16>, 12> is_match, rep0_long;
  std::array<Lzma::Prob, 12> is_rep, is_rep0, is_rep1, is_rep2;
  std::array<std::array<Lzma::Prob, 64>, 4> slots;
  std::array<Lzma::Prob, 115> special;
  std::array<Lzma::Prob, 16> align;
  for (auto& a : is_match) a.fill(1024);
  for (auto& a : rep0_long) a.fill(1024);
  for (auto* a : {&is_rep, &is_rep0, &is_rep1, &is_rep2}) a->fill(1024);
  for (auto& a : slots) a.fill(1024);
  special.fill(1024);
  align.fill(1024);
  Length len, rep_len;
  std::uint32_t state = 0, r0 = 0, r1 = 0, r2 = 0, r3 = 0;
  while (r.ok && out.size() < size) {
    const auto ps = static_cast<std::uint32_t>(out.size()) & ((1u << pb) - 1);
    if (r.bit(is_match[state][ps]) == 0) {
      const std::uint32_t before = out.empty() ? 0 : out.back();
      const auto low = static_cast<std::uint32_t>(out.size()) & ((1u << lp) - 1);
      Lzma::Prob* p = literal.data() + std::size_t{0x300} * ((low << lc) + (before >> (8 - lc)));
      std::uint32_t m = 1;
      if (state >= 7) {
        std::uint32_t was = out[out.size() - r0 - 1];
        do {
          const std::uint32_t w = was >> 7 & 1u;
          was <<= 1;
          const std::uint32_t b = r.bit(p[((1 + w) << 8) + m]);
          m = m << 1 | b;
          if (w != b) break;
        } while (m < 0x100);
      }
      while (m < 0x100) m = m << 1 | r.bit(p[m]);
      out.push_back(static_cast<std::uint8_t>(m));
      state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
      continue;
    }
    std::uint32_t n = 0;
    if (r.bit(is_rep[state]) != 0) {
      if (out.empty()) return std::nullopt;
      if (r.bit(is_rep0[state]) == 0) {
        if (r.bit(rep0_long[state][ps]) == 0) {
          state = state < 7 ? 9 : 11;
          if (r0 >= out.size()) return std::nullopt;
          out.push_back(out[out.size() - r0 - 1]);
          continue;
        }
      } else {
        std::uint32_t back = 0;
        if (r.bit(is_rep1[state]) == 0) {
          back = r1;
        } else {
          if (r.bit(is_rep2[state]) == 0) {
            back = r2;
          } else {
            back = r3;
            r3 = r2;
          }
          r2 = r1;
        }
        r1 = r0;
        r0 = back;
      }
      n = rep_len.read(r, ps);
      state = state < 7 ? 8 : 11;
    } else {
      r3 = r2;
      r2 = r1;
      r1 = r0;
      n = len.read(r, ps);
      state = state < 7 ? 7 : 10;
      const std::uint32_t slot = r.tree(slots[n < 3 ? n : 3].data(), 6);
      r0 = slot;
      if (slot >= 4) {
        const int bits = static_cast<int>(slot >> 1) - 1;
        r0 = (2 | (slot & 1u)) << bits;
        if (slot < 14) {
          r0 += r.reverse(special.data() + r0 - slot, bits);
        } else {
          r0 += r.direct(bits - 4) << 4;
          r0 += r.reverse(align.data(), 4);
        }
      }
      if (r0 == 0xFFFFFFFFu) return std::nullopt;  // an end mark, which our streams don't have
    }
    n += 2;
    if (r0 >= out.size() || r0 >= dict || out.size() + n > size) return std::nullopt;
    for (; n != 0; --n) out.push_back(out[out.size() - r0 - 1]);
  }
  r.normal();
  if (!r.ok || r.code != 0 || r.at != packed.size()) return std::nullopt;
  return out;
}

}  // namespace en::shell::check
