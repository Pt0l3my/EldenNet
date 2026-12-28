// SHA-256 from FIPS 180-4: the message padded to a multiple of 64 bytes with a 1 bit, zeros and its length in bits,
// then each block's 64-word schedule and 64 rounds. The round constants are the first 32 bits of the fractional parts
// of the cube roots of the first 64 primes, and the initial hash those of the square roots of the first 8 (§4.2.2,
// §5.3.3).
#include "sha256.hpp"

#include <algorithm>
#include <cstddef>

#include "en/core/sum.hpp"

namespace en::core::speech {
namespace {

constexpr std::array<std::uint32_t, 64> kK = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

constexpr std::uint32_t rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

void block(std::array<std::uint32_t, 8>& h, const std::uint8_t* b) {
  std::array<std::uint32_t, 64> w{};
  for (std::size_t t = 0; t < 16; ++t) {
    w[t] = (std::uint32_t{b[4 * t]} << 24) | (std::uint32_t{b[4 * t + 1]} << 16) | (std::uint32_t{b[4 * t + 2]} << 8) |
           std::uint32_t{b[4 * t + 3]};
  }
  for (std::size_t t = 16; t < 64; ++t) {
    const std::uint32_t s0 = rotr(w[t - 15], 7) ^ rotr(w[t - 15], 18) ^ (w[t - 15] >> 3);
    const std::uint32_t s1 = rotr(w[t - 2], 17) ^ rotr(w[t - 2], 19) ^ (w[t - 2] >> 10);
    w[t] = w[t - 16] + s0 + w[t - 7] + s1;
  }
  std::uint32_t a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
  for (std::size_t t = 0; t < 64; ++t) {
    const std::uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + kK[t] + w[t];
    const std::uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & bb) ^ (a & c) ^ (bb & c));
    hh = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = bb;
    bb = a;
    a = t1 + t2;
  }
  h[0] += a;
  h[1] += bb;
  h[2] += c;
  h[3] += d;
  h[4] += e;
  h[5] += f;
  h[6] += g;
  h[7] += hh;
}

}  // namespace

std::array<std::uint8_t, 32> sha256(std::string_view data) {
  Sum s;
  s.add(data);
  return s.end();
}

std::string sha256_hex(std::string_view data) {
  Sum s;
  s.add(data);
  return s.hex();
}

}  // namespace en::core::speech

namespace en::core {

void Sum::add(std::string_view piece) {
  // SAFETY: a text's characters seen as bytes, its own length.
  const auto* bytes = reinterpret_cast<const std::uint8_t*>(piece.data());
  std::size_t left = piece.size();
  bytes_ += left;
  if (resting_ != 0) {
    const std::size_t n = std::min(left, rest_.size() - resting_);
    std::copy_n(bytes, n, rest_.begin() + static_cast<std::ptrdiff_t>(resting_));
    resting_ += n;
    bytes += n;
    left -= n;
    if (resting_ < rest_.size()) return;
    speech::block(h_, rest_.data());
  }
  for (; left >= rest_.size(); bytes += rest_.size(), left -= rest_.size()) speech::block(h_, bytes);
  std::copy_n(bytes, left, rest_.begin());
  resting_ = left;
}

std::array<std::uint8_t, 32> Sum::end() {
  const std::uint64_t bits = bytes_ * 8;
  std::array<char, 72> tail{};
  tail[0] = static_cast<char>(0x80);
  const std::size_t zeros = (resting_ + 1 + 8 <= rest_.size() ? 64 : 128) - resting_ - 8;  // and the 1 bit's byte
  for (std::size_t k = 0; k < 8; ++k) tail[zeros + k] = static_cast<char>(bits >> (56 - 8 * k) & 0xFF);
  add(std::string_view(tail.data(), zeros + 8));
  std::array<std::uint8_t, 32> out{};
  for (std::size_t k = 0; k < out.size(); ++k) out[k] = static_cast<std::uint8_t>(h_[k / 4] >> (24 - 8 * (k % 4)));
  return out;
}

std::string Sum::hex() {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out;
  for (const std::uint8_t b : end()) {
    out += kHex[b >> 4];
    out += kHex[b & 0x0F];
  }
  return out;
}

}  // namespace en::core
