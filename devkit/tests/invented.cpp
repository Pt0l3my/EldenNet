#include "invented.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

#include "en/dk/archive.hpp"
#include "en/dk/sha256.hpp"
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
      const auto part = [&](std::size_t field, const Bytes& given, unsigned length, const auto& ranges) {
        put(field, extra, 8);
        for (unsigned i = 0; i < length; ++i) {
          put(extra + i, given.empty() ? e.hash >> (i % 8) : std::to_integer<std::uint64_t>(given[i]), 1);
        }
        extra += length;
        put(extra, ranges.size(), 4);
        extra += 4;
        for (const auto& [from, to] : ranges) {
          put(extra, from, 8);
          put(extra + 8, to, 8);
          extra += 16;
        }
      };
      using Ranges = std::vector<std::pair<std::uint64_t, std::uint64_t>>;
      constexpr std::uint64_t kNone = ~std::uint64_t{0};
      if (e.digest) {  // over the whole file
        part(at + 24, e.digest_bytes, 32, e.digest_ranges.empty() ? Ranges{{0, e.stored}} : e.digest_ranges);
      }
      if (e.key) {  // a range at the front, and an empty one
        const std::uint64_t half = std::max<std::uint64_t>(16, e.stored / 32 * 16);
        part(at + 32, e.key_bytes, 16, e.key_ranges.empty() ? Ranges{{0, half}, {kNone, kNone}} : e.key_ranges);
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

namespace {

std::uint8_t field_times(std::uint8_t a, std::uint8_t b) {
  std::uint8_t r = 0;
  for (; b != 0; b = static_cast<std::uint8_t>(b >> 1)) {
    if ((b & 1) != 0) r ^= a;
    a = static_cast<std::uint8_t>((a << 1) ^ ((a & 0x80) != 0 ? 0x1b : 0));
  }
  return r;
}

// §5.1.1: the inverse, found by trying, then the matrix bit by bit.
std::uint8_t substitute(std::uint8_t v) {
  std::uint8_t inverse = 0;
  for (unsigned i = 1; i < 256 && v != 0; ++i) {
    if (field_times(v, static_cast<std::uint8_t>(i)) == 1) inverse = static_cast<std::uint8_t>(i);
  }
  std::uint8_t out = 0;
  for (unsigned bit = 0; bit < 8; ++bit) {
    unsigned b = (0x63u >> bit) & 1;
    for (const unsigned from : {0u, 4u, 5u, 6u, 7u}) b ^= (inverse >> ((bit + from) % 8)) & 1u;
    out = static_cast<std::uint8_t>(out | (b << bit));
  }
  return out;
}

}  // namespace

Bytes aes_encrypt(std::span<const std::byte> key, std::span<const std::byte> blocks) {
  static const std::array<std::uint8_t, 256> box = [] {
    std::array<std::uint8_t, 256> b{};
    for (unsigned i = 0; i < 256; ++i) b[i] = substitute(static_cast<std::uint8_t>(i));
    return b;
  }();
  if (key.size() != 16 || blocks.size() % 16 != 0) std::abort();
  std::array<std::uint8_t, 176> w{};
  for (std::size_t i = 0; i < 16; ++i) w[i] = std::to_integer<std::uint8_t>(key[i]);
  std::uint8_t constant = 1;
  for (std::size_t i = 16; i < w.size(); i += 4) {
    std::array<std::uint8_t, 4> t = {w[i - 4], w[i - 3], w[i - 2], w[i - 1]};
    if (i % 16 == 0) {
      t = {static_cast<std::uint8_t>(box[t[1]] ^ constant), box[t[2]], box[t[3]], box[t[0]]};
      constant = field_times(constant, 2);
    }
    for (std::size_t j = 0; j < 4; ++j) w[i + j] = static_cast<std::uint8_t>(w[i + j - 16] ^ t[j]);
  }
  Bytes out(blocks.begin(), blocks.end());
  for (std::size_t at = 0; at < out.size(); at += 16) {
    std::array<std::uint8_t, 16> s{};
    for (std::size_t i = 0; i < 16; ++i) s[i] = static_cast<std::uint8_t>(std::to_integer<std::uint8_t>(out[at + i]) ^ w[i]);
    for (std::size_t round = 1; round <= 10; ++round) {
      std::array<std::uint8_t, 16> t{};
      for (std::size_t i = 0; i < 16; ++i) t[i] = box[s[(i + 4 * (i % 4)) % 16]];  // SubBytes and ShiftRows
      if (round != 10) {
        for (std::size_t c = 0; c < 16; c += 4) {
          const std::array<std::uint8_t, 4> a = {t[c], t[c + 1], t[c + 2], t[c + 3]};
          for (std::size_t i = 0; i < 4; ++i) {
            t[c + i] = static_cast<std::uint8_t>(field_times(a[i], 2) ^ field_times(a[(i + 1) % 4], 3) ^ a[(i + 2) % 4] ^
                                                 a[(i + 3) % 4]);
          }
        }
      }
      for (std::size_t i = 0; i < 16; ++i) s[i] = static_cast<std::uint8_t>(t[i] ^ w[16 * round + i]);
    }
    for (std::size_t i = 0; i < 16; ++i) out[at + i] = static_cast<std::byte>(s[i]);
  }
  return out;
}

bool MemoryFile::read(std::uint64_t offset, std::span<std::byte> dst) const noexcept {
  ++reads;
  bytes_read += dst.size();
  if (fails || offset > bytes_.size() || dst.size() > bytes_.size() - offset) return false;
  std::copy_n(bytes_.begin() + static_cast<std::ptrdiff_t>(offset), dst.size(), dst.begin());
  return true;
}

Packed pack(Rng& rng, const std::vector<Stored>& files, std::uint32_t buckets, DigestOf digest_of) {
  Packed p;
  p.index.buckets = buckets;
  for (const Stored& f : files) {
    const auto hash = en::dk::hash_path(f.path);
    if (!hash) std::abort();
    Entry e;
    e.hash = *hash;
    e.at = p.data.size();
    Bytes stored = f.bytes;
    stored.resize((stored.size() + 15) / 16 * 16);
    const Bytes clear = stored;
    e.stored = static_cast<std::uint32_t>(stored.size());
    e.own = f.own_size ? static_cast<std::uint32_t>(f.bytes.size()) : 0;
    e.key = f.encrypted;
    if (f.encrypted) {  // the first block, an empty range, and everything past the middle
      e.key_bytes = random_bytes(rng, 16);
      const std::uint64_t middle = std::max<std::uint64_t>(16, e.stored / 32 * 16);
      e.key_ranges = {{0, std::min<std::uint64_t>(16, e.stored)}, {~std::uint64_t{0}, ~std::uint64_t{0}}};
      if (middle < e.stored) e.key_ranges.emplace_back(middle, e.stored);
      for (const auto& [from, to] : e.key_ranges) {
        if (from == to) continue;
        const Bytes closed = aes_encrypt(e.key_bytes, std::span(stored).subspan(from, to - from));
        std::copy(closed.begin(), closed.end(), stored.begin() + static_cast<std::ptrdiff_t>(from));
      }
    }
    en::dk::Sha256 sum;
    const auto salt = std::as_bytes(std::span(p.index.salt));
    if (digest_of.salt_before) sum.add(salt);
    sum.add(digest_of.decrypted ? clear : stored);
    if (digest_of.salt_after) sum.add(salt);
    const auto digest = sum.finish();
    e.digest_bytes.assign(digest.begin(), digest.end());
    append(p.data, stored);
    p.index.entries.push_back(std::move(e));
  }
  return p;
}

Bytes dcx(std::string_view packing, std::span<const std::byte> packed, std::uint32_t unpacked) {
  Bytes out(0x4c);
  const auto letters = [&](std::size_t at, std::string_view s) {
    for (std::size_t i = 0; i < s.size(); ++i) out[at + i] = static_cast<std::byte>(s[i]);
  };
  const auto put = [&](std::size_t at, std::size_t v) {
    for (std::size_t i = 0; i < 4; ++i) out[at + i] = static_cast<std::byte>((v >> (24 - 8 * i)) & 0xff);
  };
  letters(0x00, "DCX");
  put(0x04, 0x11000);
  put(0x08, 0x18);
  put(0x0c, 0x24);
  put(0x10, 0x44);
  put(0x14, 0x4c);
  letters(0x18, "DCS");
  put(0x1c, unpacked);
  put(0x20, packed.size());
  letters(0x24, "DCP");
  letters(0x28, packing);
  put(0x2c, 0x20);
  out[0x30] = std::byte{6};
  letters(0x44, "DCA");
  put(0x48, 8);
  append(out, packed);
  return out;
}

Bytes squeeze(std::span<const std::byte> bytes) {
  Bytes out;
  for (std::size_t i = 0; i < bytes.size();) {
    std::size_t n = 1;
    while (n < 255 && i + n < bytes.size() && bytes[i + n] == bytes[i]) ++n;
    out.push_back(static_cast<std::byte>(n));
    out.push_back(bytes[i]);
    i += n;
  }
  return out;
}

bool unsqueeze(std::span<const std::byte> squeezed, std::span<std::byte> out) {
  std::size_t at = 0;
  for (std::size_t i = 0; i + 1 < squeezed.size(); i += 2) {
    const std::size_t n = std::to_integer<std::size_t>(squeezed[i]);
    if (n > out.size() - at) return false;
    std::fill_n(out.begin() + static_cast<std::ptrdiff_t>(at), n, squeezed[i + 1]);
    at += n;
  }
  return at == out.size() && squeezed.size() % 2 == 0;
}

bool StandInKraken::unpack(en::dk::Packing, std::span<const std::byte> in, std::span<std::byte> out, std::size_t size) {
  ++calls;
  if (out.size() != size + room()) std::abort();
  std::fill_n(out.end() - 7, 7, std::byte{0xee});
  return unsqueeze(in, out.first(size));
}

namespace {

Bytes binder_into(const BinderSpec& s, const char* magic, Bytes* second) {
  Bytes out(0x40);
  const auto put = [&](std::size_t at, std::uint64_t v, unsigned n) {
    if (out.size() < at + n) out.resize(at + n);
    for (unsigned i = 0; i < n; ++i) {
      out[s.big ? at + n - 1 - i : at + i] = static_cast<std::byte>((v >> (8 * i)) & 0xff);
    }
  };
  const auto turned = [&](unsigned v) {
    unsigned r = 0;
    for (unsigned i = 0; i < 8; ++i) r |= ((v >> i) & 1) << (7 - i);
    return s.bits_turned ? r : v;
  };
  const bool ids = (s.form & 0x02) != 0, names = (s.form & 0x0c) != 0, far_places = (s.form & 0x10) != 0,
             sizes = (s.form & 0x20) != 0, id_last = s.form == 0x04;
  const std::size_t record = 0x10u + (far_places ? 8u : 4u) + (sizes ? 8u : 0u) + (ids ? 4u : 0u) + (names ? 4u : 0u) +
                             (id_last ? 8u : 0u);
  for (std::size_t i = 0; i < 4; ++i) out[i] = static_cast<std::byte>(magic[i]);
  out[0x09] = static_cast<std::byte>(s.big ? 1 : 0);
  out[0x0a] = static_cast<std::byte>(s.bits_turned ? 1 : 0);
  put(0x0c, s.files.size(), 4);
  put(0x10, 0x40, 8);
  put(0x20, record, 8);
  out[0x30] = static_cast<std::byte>(s.wide ? 1 : 0);
  out[0x31] = static_cast<std::byte>(turned(s.form));
  std::size_t extra = 0x40 + record * s.files.size();
  out.resize(extra);
  std::vector<std::size_t> name_at;
  for (const Inner& f : s.files) {
    name_at.push_back(extra);
    if (!names) continue;
    for (std::size_t i = 0; i <= f.name.size(); ++i) {
      put(extra, i < f.name.size() ? static_cast<unsigned char>(f.name[i]) : 0u, s.wide ? 2 : 1);
      extra += s.wide ? 2 : 1;
    }
  }
  extra = (extra + 15) / 16 * 16;
  out.resize(extra);
  put(0x28, second == nullptr ? extra : 0, 8);
  Bytes& bytes = second == nullptr ? out : *second;
  extra = bytes.size();
  for (std::size_t i = 0; i < s.files.size(); ++i) {
    const Inner& f = s.files[i];
    std::size_t at = 0x40 + record * i;
    const auto next = [&](std::uint64_t v, unsigned n) {
      put(at, v, n);
      at += n;
    };
    next(turned(0x40u | (f.packed ? 1u : 0u)), 1);
    next(0, 3);
    next(0xffffffffu, 4);
    next(f.bytes.size(), 8);
    if (sizes) next(f.bytes.size(), 8);
    next(extra, far_places ? 8 : 4);
    if (ids) next(static_cast<std::uint32_t>(f.id), 4);
    if (names) next(name_at[i], 4);
    if (id_last) next(static_cast<std::uint32_t>(f.id), 4);
    append(bytes, f.bytes);
    extra = bytes.size();
  }
  return out;
}

}  // namespace

Bytes binder(const BinderSpec& s) { return binder_into(s, "BND4", nullptr); }

std::pair<Bytes, Bytes> split_binder(const BinderSpec& s) {
  Bytes second(0x30);
  for (std::size_t i = 0; i < 4; ++i) second[i] = static_cast<std::byte>("BDF4"[i]);
  second[0x10] = std::byte{0x30};
  Bytes first = binder_into(s, "BHF4", &second);
  return {std::move(first), std::move(second)};
}

}  // namespace invented
