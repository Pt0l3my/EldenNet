#include "en/dk/aes.hpp"

#include "bignum.hpp"

namespace en::dk {
namespace {

// The byte field of FIPS 197 §4: products modulo x^8 + x^4 + x^3 + x + 1.
constexpr std::uint8_t times(std::uint8_t a, std::uint8_t b) noexcept {
  unsigned r = 0;
  unsigned x = a;
  for (unsigned bits = b; bits != 0; bits >>= 1) {
    if ((bits & 1) != 0) r ^= x;
    x = (x << 1) ^ ((x & 0x80) != 0 ? 0x11bu : 0u);
  }
  return static_cast<std::uint8_t>(r);
}

constexpr std::uint32_t word(std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d) noexcept {
  return (std::uint32_t{a} << 24) | (std::uint32_t{b} << 16) | (std::uint32_t{c} << 8) | d;
}

struct Tables {
  std::array<std::uint8_t, 256> substitute{};  // §5.1.1's S-box
  std::array<std::uint8_t, 256> back{};        // its inverse
  std::array<std::uint32_t, 256> column{};     // of one byte: the inverse S-box, then MixColumns' inverse (§5.3.3)
};

// Worked out by the compiler from the standard's own definitions: the inverse in the field, then §5.1.1's bit matrix.
constexpr Tables make_tables() noexcept {
  Tables t;
  std::array<std::uint8_t, 256> power{};
  std::array<std::uint8_t, 256> log{};
  std::uint8_t x = 1;
  for (unsigned i = 0; i < 255; ++i) {
    power[i] = x;
    log[x] = static_cast<std::uint8_t>(i);
    x = times(x, 3);  // 3 generates every non-zero element
  }
  for (unsigned i = 0; i < 256; ++i) {
    const unsigned inverse = i == 0 ? 0u : power[(255u - log[i]) % 255u];
    unsigned s = inverse;
    for (unsigned turn = 1; turn < 5; ++turn) s ^= (inverse << turn) | (inverse >> (8 - turn));
    t.substitute[i] = static_cast<std::uint8_t>((s & 0xff) ^ 0x63);
    t.back[t.substitute[i]] = static_cast<std::uint8_t>(i);
  }
  for (unsigned i = 0; i < 256; ++i) {
    const std::uint8_t b = t.back[i];
    t.column[i] = word(times(b, 0x0e), times(b, 0x09), times(b, 0x0d), times(b, 0x0b));
  }
  return t;
}

constexpr Tables kTables = make_tables();
static_assert(kTables.substitute[0x53] == 0xed);  // FIPS 197 §5.1.1's own example

constexpr std::uint32_t turned(std::uint32_t v, unsigned bits) noexcept { return (v >> bits) | (v << (32 - bits)); }

constexpr std::uint32_t each_byte(const std::array<std::uint8_t, 256>& box, std::uint32_t v) noexcept {
  return word(box[v >> 24], box[(v >> 16) & 0xff], box[(v >> 8) & 0xff], box[v & 0xff]);
}

std::uint32_t load(const std::byte* p) noexcept {
  return word(std::to_integer<std::uint8_t>(p[0]), std::to_integer<std::uint8_t>(p[1]),
              std::to_integer<std::uint8_t>(p[2]), std::to_integer<std::uint8_t>(p[3]));
}

void store(std::byte* p, std::uint32_t v) noexcept {
  for (unsigned i = 0; i < 4; ++i) p[i] = static_cast<std::byte>((v >> (24 - 8 * i)) & 0xff);
}

// One column of a round: the inverse of ShiftRows picks a byte from each of four columns.
std::uint32_t mixed(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) noexcept {
  return kTables.column[a >> 24] ^ turned(kTables.column[(b >> 16) & 0xff], 8) ^
         turned(kTables.column[(c >> 8) & 0xff], 16) ^ turned(kTables.column[d & 0xff], 24);
}

std::uint32_t last(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) noexcept {
  return word(kTables.back[a >> 24], kTables.back[(b >> 16) & 0xff], kTables.back[(c >> 8) & 0xff],
              kTables.back[d & 0xff]);
}

}  // namespace

// §5.2's key expansion, then §5.3.5's equivalent inverse cipher: the round keys in reverse, all but the outer two
// through the inverse of MixColumns.
AesKey::AesKey(std::span<const std::byte, kBytes> key) noexcept {
  std::array<std::uint32_t, 44> w;
  for (std::size_t i = 0; i < 4; ++i) w[i] = load(key.data() + 4 * i);
  std::uint8_t constant = 1;
  for (std::size_t i = 4; i < w.size(); ++i) {
    std::uint32_t v = w[i - 1];
    if (i % 4 == 0) {
      v = each_byte(kTables.substitute, turned(v, 24)) ^ (std::uint32_t{constant} << 24);
      constant = times(constant, 2);
    }
    w[i] = w[i - 4] ^ v;
  }
  for (std::size_t round = 0; round <= 10; ++round) {
    for (std::size_t i = 0; i < 4; ++i) {
      std::uint32_t v = w[4 * (10 - round) + i];
      if (round != 0 && round != 10) {
        v = each_byte(kTables.substitute, v);  // so that `mixed`, which undoes it, leaves MixColumns' inverse alone
        v = mixed(v, v, v, v);
      }
      round_[4 * round + i] = v;
    }
  }
  big::wipe(w.data(), sizeof(w));
}

AesKey::AesKey(AesKey&& other) noexcept : round_(other.round_) { big::wipe(other.round_.data(), sizeof(round_)); }

AesKey& AesKey::operator=(AesKey&& other) noexcept {
  if (this != &other) {
    round_ = other.round_;
    big::wipe(other.round_.data(), sizeof(round_));
  }
  return *this;
}

AesKey::~AesKey() { big::wipe(round_.data(), sizeof(round_)); }

bool AesKey::decrypt(std::span<std::byte> blocks) const noexcept {
  if (blocks.size() % kBytes != 0) return false;
  for (std::size_t at = 0; at < blocks.size(); at += kBytes) {
    std::byte* const p = blocks.data() + at;
    std::uint32_t a = load(p) ^ round_[0];
    std::uint32_t b = load(p + 4) ^ round_[1];
    std::uint32_t c = load(p + 8) ^ round_[2];
    std::uint32_t d = load(p + 12) ^ round_[3];
    for (std::size_t r = 4; r < 40; r += 4) {
      const std::uint32_t e = mixed(a, d, c, b) ^ round_[r];
      const std::uint32_t f = mixed(b, a, d, c) ^ round_[r + 1];
      const std::uint32_t g = mixed(c, b, a, d) ^ round_[r + 2];
      const std::uint32_t h = mixed(d, c, b, a) ^ round_[r + 3];
      a = e;
      b = f;
      c = g;
      d = h;
    }
    store(p, last(a, d, c, b) ^ round_[40]);
    store(p + 4, last(b, a, d, c) ^ round_[41]);
    store(p + 8, last(c, b, a, d) ^ round_[42]);
    store(p + 12, last(d, c, b, a) ^ round_[43]);
  }
  return true;
}

}  // namespace en::dk
