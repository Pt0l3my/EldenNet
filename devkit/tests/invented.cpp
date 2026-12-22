#include "invented.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

#include "en/proto/base64.hpp"

namespace invented {
namespace big = en::dk::big;

namespace {

using Half = big::Limbs<16>;
using Whole = big::Limbs<32>;

// a^e mod n for an odd n and an e as long as n.
template <std::size_t L>
big::Limbs<L> power(const big::Limbs<L>& a, const big::Limbs<L>& e, const big::Limbs<L>& n) {
  const std::uint64_t inverse = big::negative_inverse(n[0]);
  big::Limbs<L> square, x, r, one{};
  one[0] = 1;
  big::square_of_r(square, n);
  big::montgomery(x, a, square, n, inverse);
  big::montgomery(r, one, square, n, inverse);
  for (std::size_t bit = 64 * L; bit-- != 0;) {
    big::montgomery(r, r, r, n, inverse);
    if (((e[bit / 64] >> (bit % 64)) & 1) != 0) big::montgomery(r, r, x, n, inverse);
  }
  big::montgomery(r, r, one, n, inverse);
  return r;
}

template <std::size_t L>
std::uint32_t mod_small(const big::Limbs<L>& a, std::uint32_t m) {
  std::uint64_t r = 0;
  for (std::size_t i = L; i-- != 0;) {
    r = ((r << 32) | (a[i] >> 32)) % m;
    r = ((r << 32) | (a[i] & 0xffffffffu)) % m;
  }
  return static_cast<std::uint32_t>(r);
}

// Miller and Rabin's test, `rounds` times.
bool probably_prime(Rng& rng, const Half& p, int rounds) {
  for (std::uint32_t q = 3; q < 2000; q += 2) {
    if (mod_small(p, q) == 0) return false;
  }
  Half less = p;
  less[0] -= 1;
  Half odd = less;
  int twos = 0;
  while ((odd[0] & 1) == 0) {
    for (std::size_t i = 0; i < odd.size(); ++i) odd[i] = (odd[i] >> 1) | (i + 1 < odd.size() ? odd[i + 1] << 63 : 0);
    ++twos;
  }
  Half one{};
  one[0] = 1;
  for (int round = 0; round < rounds; ++round) {
    Half a{};
    a[0] = rng() | 2;
    Half x = power(a, odd, p);
    if (x == one || x == less) continue;
    bool composite = true;
    for (int i = 1; i < twos && composite; ++i) {
      Half two{};
      two[0] = 2;
      x = power(x, two, p);
      composite = x != less;
    }
    if (composite) return false;
  }
  return true;
}

Half prime(Rng& rng, std::uint32_t exponent) {
  for (;;) {
    Half p;
    for (std::uint64_t& limb : p) limb = rng();
    p[0] |= 1;
    p.back() |= 3ull << 62;  // so that a product of two has all its 2,048 bits
    // The exponent (a prime here) must not divide p - 1.
    if (mod_small(p, exponent) != 1 && probably_prime(rng, p, 12)) return p;
  }
}

Whole product(const Half& a, const Half& b) {
  Whole r{};
  for (std::size_t i = 0; i < a.size(); ++i) {
    std::uint64_t carry = 0;
    for (std::size_t j = 0; j < b.size(); ++j) {
      const big::u128 v = static_cast<big::u128>(a[i]) * b[j] + r[i + j] + carry;
      r[i + j] = static_cast<std::uint64_t>(v);
      carry = static_cast<std::uint64_t>(v >> 64);
    }
    r[i + b.size()] = carry;
  }
  return r;
}

void append(Bytes& out, std::span<const std::byte> bytes) { out.insert(out.end(), bytes.begin(), bytes.end()); }

Bytes element(unsigned tag, std::span<const std::byte> content) {
  Bytes out{static_cast<std::byte>(tag)};
  const std::size_t n = content.size();
  if (n >= 0x100) {
    out.push_back(std::byte{0x82});
    out.push_back(static_cast<std::byte>(n >> 8));
  } else if (n >= 0x80) {
    out.push_back(std::byte{0x81});
  }
  out.push_back(static_cast<std::byte>(n & 0xff));
  append(out, content);
  return out;
}

Bytes whole_number(std::span<const std::byte> big_endian) {
  while (big_endian.size() > 1 && big_endian[0] == std::byte{0}) big_endian = big_endian.subspan(1);
  Bytes content;
  if (big_endian[0] >= std::byte{0x80}) content.push_back(std::byte{0});
  append(content, big_endian);
  return element(0x02, content);
}

}  // namespace

Bytes random_bytes(Rng& rng, std::size_t n) {
  Bytes out(n);
  for (std::byte& b : out) b = static_cast<std::byte>(rng() & 0xff);
  return out;
}

Pair::Pair(Rng& rng, std::uint32_t exponent) : exponent_(exponent) {
  Half p = prime(rng, exponent);
  Half q = prime(rng, exponent);
  n_ = product(p, q);
  p[0] -= 1;
  q[0] -= 1;
  const Whole phi = product(p, q);
  // d = (k phi + 1) / e, for the k below e with which the division is exact.
  const std::uint64_t rest = mod_small(phi, exponent);
  std::uint64_t k = 1;
  while ((k * rest + 1) % exponent != 0) ++k;
  std::array<std::uint32_t, 65> value{};
  std::uint64_t carry = 1;
  for (std::size_t i = 0; i < 64; ++i) {
    const std::uint64_t word = i % 2 == 0 ? phi[i / 2] & 0xffffffffu : phi[i / 2] >> 32;
    carry += word * k;
    value[i] = static_cast<std::uint32_t>(carry);
    carry >>= 32;
  }
  value[64] = static_cast<std::uint32_t>(carry);
  std::uint64_t r = 0;
  for (std::size_t i = 65; i-- != 0;) {
    r = (r << 32) | value[i];
    const std::uint64_t digit = r / exponent;
    r %= exponent;
    if (i < 64) d_[i / 2] |= digit << (i % 2 == 0 ? 0 : 32);
  }
  if (r != 0) std::abort();  // the arithmetic above is wrong
}

Bytes Pair::modulus() const {
  Bytes out(256);
  big::to_big_endian(std::span<std::byte>(out), n_);
  return out;
}

en::dk::PublicKey Pair::key() const {
  auto key = en::dk::PublicKey::make(modulus(), exponent_);
  if (!key) std::abort();
  return std::move(*key);
}

Bytes Pair::close(std::span<const std::byte> block) const {
  Whole m;
  big::from_big_endian(m, block);
  Bytes out(256);
  big::to_big_endian(std::span<std::byte>(out), power(m, d_, n_));
  return out;
}

Bytes Pair::close_all(std::span<const std::byte> plain) const {
  Bytes out;
  for (std::size_t at = 0; at < plain.size(); at += 255) {
    Bytes block(256);
    const std::span<const std::byte> part = plain.subspan(at, std::min<std::size_t>(255, plain.size() - at));
    std::copy(part.begin(), part.end(), block.begin() + 1);
    append(out, close(block));
  }
  return out;
}

Bytes der_of(std::span<const std::byte> modulus, std::span<const std::byte> exponent) {
  Bytes content = whole_number(modulus);
  append(content, whole_number(exponent));
  return element(0x30, content);
}

Bytes Pair::der() const {
  const std::array<std::byte, 4> e = {static_cast<std::byte>(exponent_ >> 24), static_cast<std::byte>(exponent_ >> 16),
                                      static_cast<std::byte>(exponent_ >> 8), static_cast<std::byte>(exponent_)};
  return der_of(modulus(), e);
}

Bytes Pair::spki() const {
  // AlgorithmIdentifier for rsaEncryption (RFC 8017 appendix C), then the key in a bit string.
  constexpr std::array<unsigned char, 15> kAlgorithm = {0x30, 0x0d, 0x06, 0x09, 0x2a, 0x86, 0x48, 0x86,
                                                        0xf7, 0x0d, 0x01, 0x01, 0x01, 0x05, 0x00};
  Bytes content;
  append(content, std::as_bytes(std::span(kAlgorithm)));
  Bytes bits{std::byte{0}};
  append(bits, der());
  append(content, element(0x03, bits));
  return element(0x30, content);
}

std::string Pair::pem(std::size_t line, const char* end) const {
  const Bytes bytes = der();
  const std::string text =
      en::proto::base64_encode(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
  std::string out = std::string("-----BEGIN RSA PUBLIC KEY-----") + end;
  for (std::size_t at = 0; at < text.size(); at += line) out += text.substr(at, line) + end;
  return out + "-----END RSA PUBLIC KEY-----" + end;
}

Bytes wide(std::string_view text) {
  Bytes out;
  for (const char c : text) {
    out.push_back(static_cast<std::byte>(c));
    out.push_back(std::byte{0});
  }
  return out;
}

IndexSpec spec(Rng& rng, std::size_t entries, std::uint32_t buckets) {
  IndexSpec s;
  s.buckets = buckets;
  std::uint64_t at = 0;
  for (std::size_t i = 0; i < entries; ++i) {
    Entry e;
    e.hash = rng();
    e.own = static_cast<std::uint32_t>(1 + rng() % 5000);
    e.stored = (e.own + 15) / 16 * 16;
    e.at = at;
    e.digest = i % 3 != 0;
    e.key = i % 4 != 0;
    at += e.stored;
    s.entries.push_back(e);
  }
  return s;
}

WrittenIndex write(const IndexSpec& s) {
  WrittenIndex w;
  Bytes& out = w.plain;
  const auto put = [&](std::size_t at, std::uint64_t v, unsigned n) {
    if (out.size() < at + n) out.resize(at + n);
    for (unsigned i = 0; i < n; ++i) {
      out[s.big ? at + n - 1 - i : at + i] = static_cast<std::byte>((v >> (8 * i)) & 0xff);
    }
  };
  out.resize(0x1c);
  for (std::size_t i = 0; i < 4; ++i) out[i] = static_cast<std::byte>("BHD5"[i]);
  out[4] = s.big ? std::byte{0} : std::byte{0xff};
  put(0x08, 1, 4);
  for (const char c : s.salt) out.push_back(static_cast<std::byte>(c));
  const std::size_t buckets_at = (out.size() + 7) / 8 * 8;
  put(0x10, s.buckets, 4);
  put(0x14, buckets_at, 4);
  put(0x18, s.salt.size(), 4);
  const std::size_t entries_at = buckets_at + std::size_t{8} * s.buckets;
  w.entries_at = entries_at;
  std::size_t extra = entries_at + 40 * s.entries.size();
  out.resize(extra);
  std::size_t at = entries_at;
  for (std::uint32_t b = 0; b < s.buckets; ++b) {
    const std::size_t begin = at;
    std::uint32_t count = 0;
    for (const Entry& e : s.entries) {
      if (e.hash % s.buckets != b) continue;
      ++count;
      put(at, e.hash, 8);
      put(at + 8, e.stored, 4);
      put(at + 12, e.own, 4);
      put(at + 16, e.at, 8);
      if (e.digest) {  // 32 bytes, then one range over the whole file
        put(at + 24, extra, 8);
        for (unsigned i = 0; i < 32; ++i) put(extra + i, e.hash >> (i % 8), 1);
        put(extra + 32, 1, 4);
        put(extra + 36, 0, 8);
        put(extra + 44, e.stored, 8);
        extra += 52;
      }
      if (e.key) {  // 16 bytes, then a range at the front and an empty one
        put(at + 32, extra, 8);
        for (unsigned i = 0; i < 16; ++i) put(extra + i, e.hash >> (i % 8), 1);
        put(extra + 16, 2, 4);
        put(extra + 20, 0, 8);
        put(extra + 28, e.stored / 2, 8);
        put(extra + 36, ~std::uint64_t{0}, 8);
        put(extra + 44, ~std::uint64_t{0}, 8);
        extra += 52;
      }
      at += 40;
      w.bdt_bytes = std::max<std::uint64_t>(w.bdt_bytes, e.at + e.stored);
    }
    put(buckets_at + std::size_t{8} * b, count, 4);
    put(buckets_at + std::size_t{8} * b + 4, begin, 4);
  }
  put(0x0c, out.size(), 4);
  return w;
}

}  // namespace invented
