#include "en/dk/rsa.hpp"

#include <bit>

#include "bignum.hpp"

namespace en::dk {
namespace {

using big::Limbs;
using Number = std::array<std::uint64_t, PublicKey::kMaxLimbs>;

template <std::size_t L>
Limbs<L> low(const Number& a) noexcept {
  Limbs<L> r;
  for (std::size_t i = 0; i < L; ++i) r[i] = a[i];
  return r;
}

template <std::size_t L>
bool open_with(std::span<const std::byte> in, std::span<std::byte> out, const Number& modulus, const Number& square,
               std::uint64_t inverse, const Number& exponent) noexcept {
  const Limbs<L> n = low<L>(modulus);
  Limbs<L> x;
  big::from_big_endian(x, in);
  if (big::at_least(x, n)) return false;
  big::montgomery(x, x, low<L>(square), n, inverse);
  Limbs<L> r = x;
  // Square and multiply, from the bit below the exponent's highest.
  std::size_t top = L;
  while (top > 1 && exponent[top - 1] == 0) --top;
  const std::size_t bits = 64 * (top - 1) + static_cast<std::size_t>(std::bit_width(exponent[top - 1]));
  for (std::size_t bit = bits - 1; bit-- != 0;) {
    big::montgomery(r, r, r, n, inverse);
    if (((exponent[bit / 64] >> (bit % 64)) & 1) != 0) big::montgomery(r, r, x, n, inverse);
  }
  Limbs<L> one{};
  one[0] = 1;
  big::montgomery(r, r, one, n, inverse);
  big::to_big_endian(out, r);
  big::wipe(r);
  return true;
}

template <std::size_t L>
void prepare(Number& square, const Number& modulus) noexcept {
  Limbs<L> r;
  big::square_of_r(r, low<L>(modulus));
  for (std::size_t i = 0; i < L; ++i) square[i] = r[i];
}

}  // namespace

proto::Expected<PublicKey, Fault> PublicKey::make(std::span<const std::byte> modulus, std::uint64_t exponent) noexcept {
  std::array<std::byte, 8> bytes;
  for (std::size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<std::byte>((exponent >> (56 - 8 * i)) & 0xff);
  return make(modulus, bytes);
}

proto::Expected<PublicKey, Fault> PublicKey::make(std::span<const std::byte> modulus,
                                                  std::span<const std::byte> exponent) noexcept {
  const std::size_t bytes = modulus.size();
  if (bytes != 128 && bytes != 256 && bytes != 384 && bytes != 512) {
    return proto::Unexpected{Fault{FaultKind::Unsupported, 0, bytes, 0}};
  }
  if ((modulus[0] & std::byte{0x80}) == std::byte{0}) return proto::Unexpected{Fault{FaultKind::Unsupported, 0, 0, 0}};
  while (!exponent.empty() && exponent[0] == std::byte{0}) exponent = exponent.subspan(1);
  if (exponent.size() > bytes) return proto::Unexpected{Fault{FaultKind::Malformed, bytes, exponent.size(), bytes}};
  PublicKey key;
  big::from_big_endian(key.modulus_, modulus);
  big::from_big_endian(key.exponent_, exponent);
  const bool small = exponent.empty() || (exponent.size() == 1 && exponent[0] < std::byte{3});
  if ((key.modulus_[0] & 1) == 0 || (key.exponent_[0] & 1) == 0 || small || big::at_least(key.exponent_, key.modulus_)) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, 0, 0}};
  }
  key.limbs_ = bytes / 8;
  key.inverse_ = big::negative_inverse(key.modulus_[0]);
  switch (key.limbs_) {
    case 16: prepare<16>(key.square_, key.modulus_); break;
    case 32: prepare<32>(key.square_, key.modulus_); break;
    case 48: prepare<48>(key.square_, key.modulus_); break;
    default: prepare<64>(key.square_, key.modulus_); break;
  }
  return key;
}

PublicKey::PublicKey(PublicKey&& other) noexcept
    : modulus_(other.modulus_), exponent_(other.exponent_), square_(other.square_), inverse_(other.inverse_),
      limbs_(other.limbs_) {
  other.clear();
}

PublicKey& PublicKey::operator=(PublicKey&& other) noexcept {
  if (this != &other) {
    modulus_ = other.modulus_;
    square_ = other.square_;
    inverse_ = other.inverse_;
    exponent_ = other.exponent_;
    limbs_ = other.limbs_;
    other.clear();
  }
  return *this;
}

PublicKey::~PublicKey() { clear(); }

void PublicKey::clear() noexcept {
  big::wipe(modulus_);
  big::wipe(square_);
  big::wipe(&inverse_, sizeof(inverse_));
  big::wipe(exponent_);
  limbs_ = 0;
}

Exponent PublicKey::exponent() const noexcept {
  for (std::size_t i = 1; i < exponent_.size(); ++i) {
    if (exponent_[i] != 0) return Exponent::Other;
  }
  switch (exponent_[0]) {
    case 3: return Exponent::E3;
    case 5: return Exponent::E5;
    case 17: return Exponent::E17;
    case 257: return Exponent::E257;
    case 65537: return Exponent::E65537;
    default: return Exponent::Other;
  }
}

bool PublicKey::same_as(const PublicKey& other) const noexcept {
  return limbs_ == other.limbs_ && exponent_ == other.exponent_ && modulus_ == other.modulus_;
}

bool PublicKey::open(std::span<const std::byte> in, std::span<std::byte> out) const noexcept {
  if (limbs_ == 0 || in.size() != block_bytes() || out.size() != block_bytes()) return false;
  switch (limbs_) {
    case 16: return open_with<16>(in, out, modulus_, square_, inverse_, exponent_);
    case 32: return open_with<32>(in, out, modulus_, square_, inverse_, exponent_);
    case 48: return open_with<48>(in, out, modulus_, square_, inverse_, exponent_);
    default: return open_with<64>(in, out, modulus_, square_, inverse_, exponent_);
  }
}

}  // namespace en::dk
