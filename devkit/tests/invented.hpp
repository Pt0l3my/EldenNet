#pragma once
// What the devkit's tests read: RSA pairs made while the tests run, small archives' indexes written by us with invented
// entries, and executables' worth of bytes with keys planted in them. Nothing of any game is here, and no key is kept.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bignum.hpp"
#include "en/dk/dcx.hpp"
#include "en/dk/rsa.hpp"
#include "en/gal/pe.hpp"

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
  // What stands in the index for them; the writer makes something up where they are left empty.
  Bytes digest_bytes;
  Bytes key_bytes;
  std::vector<std::pair<std::uint64_t, std::uint64_t>> digest_ranges;
  std::vector<std::pair<std::uint64_t, std::uint64_t>> key_ranges;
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

// AES-128 encryption, step by step as FIPS 197 §5.1 writes it down: slow, and nothing the reader has.
Bytes aes_encrypt(std::span<const std::byte> key, std::span<const std::byte> blocks);

// A file in memory that owns its bytes, and can be told to fail.
class MemoryFile final : public en::gal::ByteSource {
 public:
  explicit MemoryFile(Bytes bytes) : bytes_(std::move(bytes)) {}
  [[nodiscard]] std::uint64_t size() const noexcept override { return bytes_.size(); }
  [[nodiscard]] bool read(std::uint64_t offset, std::span<std::byte> dst) const noexcept override;

  Bytes bytes_;
  bool fails = false;
  mutable std::atomic<std::uint64_t> reads{0};  // calls, and the bytes they asked for; any thread may read
  mutable std::atomic<std::uint64_t> bytes_read{0};
};

// An archive with files in it: their stored bytes filled up to 16, and parts of them encrypted.
struct Stored {
  std::string path;
  Bytes bytes;
  bool own_size = true;   // the index gives the size
  bool encrypted = true;
};
struct Packed {
  IndexSpec index;
  Bytes data;
};
// The digest is of the stored bytes, or of what they are decrypted, with the index's salt before or after them.
struct DigestOf {
  bool decrypted = false;
  bool salt_before = false;
  bool salt_after = false;
};
Packed pack(Rng& rng, const std::vector<Stored>& files, std::uint32_t buckets, DigestOf digest = {});

// A DCX file as the lead describes it, around bytes that are packed already.
Bytes dcx(std::string_view packing, std::span<const std::byte> packed, std::uint32_t unpacked);

// A stand-in for a packing: one byte that says how often the next one stands there, again and again.
Bytes squeeze(std::span<const std::byte> bytes);
bool unsqueeze(std::span<const std::byte> squeezed, std::span<std::byte> out);

// An Unpacker of that packing, under Kraken's name; it writes past the end as it may.
class StandInKraken final : public en::dk::Unpacker {
 public:
  [[nodiscard]] bool takes(en::dk::Packing packing) const noexcept override { return packing == en::dk::Packing::Kraken; }
  [[nodiscard]] std::size_t room() const noexcept override { return 7; }
  [[nodiscard]] bool unpack(en::dk::Packing packing, std::span<const std::byte> in, std::span<std::byte> out,
                            std::size_t size) override;
  int calls = 0;
};

struct Inner {
  std::int32_t id = 0;
  std::string name;  // ASCII
  Bytes bytes;
  bool packed = false;
};
struct BinderSpec {
  std::vector<Inner> files;
  unsigned form = 0x74;        // as its bits mean it: 0x02 numbers, 0x04 and 0x08 names, 0x10 8-byte places, 0x20 own sizes
  bool big = false;
  bool bits_turned = true;     // the form and the flags written with their bits the other way round
  bool wide = true;            // 16-bit names
};
Bytes binder(const BinderSpec& spec);
// The same in two files: the header and the names, and the bytes.
std::pair<Bytes, Bytes> split_binder(const BinderSpec& spec);

}  // namespace invented
