#pragma once
// What the devkit's tests read: RSA pairs made while the tests run, small archives' indexes written by us with invented
// entries, and executables' worth of bytes with keys planted in them. Nothing of any game is here, and no key is kept.
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <string>
#include <vector>

#include "bignum.hpp"
#include "en/dk/rsa.hpp"

namespace invented {

using Bytes = std::vector<std::byte>;
using Rng = std::mt19937_64;

Bytes random_bytes(Rng& rng, std::size_t n);

// A pair of 2,048 bits. close() is the private operation, the inverse of PublicKey::open: only the tests have one.
class Pair {
 public:
  Pair(Rng& rng, std::uint32_t exponent);

  [[nodiscard]] Bytes modulus() const;  // 256 bytes, the most significant first
  [[nodiscard]] std::uint32_t exponent() const { return exponent_; }
  [[nodiscard]] en::dk::PublicKey key() const;
  [[nodiscard]] Bytes close(std::span<const std::byte> block) const;  // 256 bytes to 256, the first of them 0
  [[nodiscard]] Bytes close_all(std::span<const std::byte> plain) const;  // an index: 255 bytes a block, zeros at the end
  [[nodiscard]] Bytes der() const;       // RSAPublicKey
  [[nodiscard]] Bytes spki() const;      // SubjectPublicKeyInfo around it
  [[nodiscard]] std::string pem(std::size_t line = 64, const char* end = "\n") const;

 private:
  en::dk::big::Limbs<32> n_{};
  en::dk::big::Limbs<32> d_{};
  std::uint32_t exponent_;
};

// RSAPublicKey for any modulus and exponent, both big-endian.
Bytes der_of(std::span<const std::byte> modulus, std::span<const std::byte> exponent);
Bytes wide(std::string_view text);  // 16-bit letters

struct Entry {
  std::uint64_t hash = 0;
  std::uint32_t stored = 0;
  std::uint32_t own = 0;
  std::uint64_t at = 0;
  bool digest = true;
  bool key = true;
};
struct IndexSpec {
  std::vector<Entry> entries;
  std::uint32_t buckets = 7;
  std::string salt = "invented";
  bool big = false;
};
struct WrittenIndex {
  Bytes plain;
  std::uint64_t bdt_bytes = 0;
  std::size_t entries_at = 0;  // where the first entry lies
};
// Entries of invented hashes and sizes, one after the other in the .bdt.
IndexSpec spec(Rng& rng, std::size_t entries, std::uint32_t buckets = 7);
WrittenIndex write(const IndexSpec& spec);

}  // namespace invented
