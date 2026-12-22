#pragma once
// An archive's index (its .bhd): the blocks it is written in, and what it says once they are open (proposal 0013 §5).
//
// The blocks are what proves a key. An index is a run of blocks as long as the key's modulus, each a number the key
// opens; a right key gives a number whose first byte is zero every time, a wrong one about once in 185 blocks. That
// holds whatever the index's format is.
//
// The format was a lead (ER08 §4.1, O48) until the owner's files confirmed it (0013 §9.1), so survey_index() refuses
// nothing: it says, in numbers, which of the lead's statements hold. In it an index is
//
//   header   "BHD5", a byte for the byte order (0xff little-endian, 0 big-endian), 3 bytes, a number, the index's size,
//            the count of buckets, where they start, the salt's length, the salt
//   bucket   a count of entries, where they start
//   entry    the path's hash (8 bytes), the stored size and the file's own size (4 each), where the file lies in the
//            .bdt, where its digest lies in the index, where its key lies (8 each; 0 for none)
//   digest   32 bytes, a count of ranges, then each range's start and end (8 each)
//   key      16 bytes, then ranges in the same form
//
// and an entry stands in the bucket whose number is its hash modulo the count of buckets.
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/rsa.hpp"
#include "en/dk/stop.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

struct IndexLimits {
  std::uint64_t max_bytes = 64ull << 20;
  std::uint32_t max_entries = 500'000;
  std::uint32_t max_ranges = 4096;  // of one digest or key
};

// Bytes of an index in the clear, wiped when they go: they hold the files' own keys.
class PlainIndex {
 public:
  explicit PlainIndex(std::vector<std::byte> bytes) noexcept : bytes_(std::move(bytes)) {}
  PlainIndex(PlainIndex&& other) noexcept : bytes_(std::move(other.bytes_)) { other.bytes_.clear(); }
  PlainIndex& operator=(PlainIndex&&) = delete;
  PlainIndex(const PlainIndex&) = delete;
  PlainIndex& operator=(const PlainIndex&) = delete;
  ~PlainIndex();

  [[nodiscard]] std::span<const std::byte> bytes() const noexcept { return bytes_; }

 private:
  std::vector<std::byte> bytes_;
};

// Whether the key opens the index's first blocks (four, or all when it has fewer): enough to pair keys with archives.
[[nodiscard]] bool opens_start(const PublicKey& key, std::span<const std::byte> index) noexcept;

// How many blocks at the front of the index the key opens before one it doesn't.
[[nodiscard]] std::uint64_t blocks_opened(const PublicKey& key, std::span<const std::byte> index) noexcept;

// The whole index in the clear: each block's number without its zero first byte. Faults: TooLarge; Malformed, when it
// is empty or not a whole number of the key's blocks; NoKey, with the block, when one doesn't open; Stopped.
[[nodiscard]] proto::Expected<PlainIndex, Fault> open_index(const PublicKey& key, std::span<const std::byte> index,
                                                            const IndexLimits& limits = {}, StopToken stop = {});

enum class ByteOrder : std::uint8_t { Little, Big, Other };

// What the lead says of each entry's digest, or key, and how often it holds.
struct PartFacts {
  std::uint64_t present = 0;  // the entry names a place for it
  std::uint64_t holds = 0;    // it lies in the index with all its ranges, each range in the file's stored bytes
  std::uint64_t ranges = 0;   // of those that hold
  std::uint64_t empty = 0;    // of those ranges, the ones of no length (both ends the same, or both -1)
  friend constexpr bool operator==(const PartFacts&, const PartFacts&) = default;
};

struct IndexFacts {
  bool magic = false;
  ByteOrder order = ByteOrder::Other;
  std::uint32_t version = 0;       // the header's number after the byte order
  bool size_holds = false;         // the size it gives reaches into the last block, and only zeros follow it
  std::uint64_t tail = 0;          // the bytes after that size
  std::uint32_t salt_length = 0;
  bool salt_in = false;            // the salt lies within that size
  std::uint32_t buckets = 0;
  std::uint64_t buckets_in = 0;    // buckets whose entries lie in the index
  std::uint32_t entry_bytes = 0;   // an entry's length by the distance between buckets' entries alone; 0 when uneven
  std::uint64_t entries = 0;
  std::uint64_t in_bucket = 0;     // entries whose hash belongs in their bucket
  std::uint64_t same_hash = 0;     // entries that repeat an earlier hash
  std::uint64_t data_in = 0;       // entries whose stored bytes lie in the .bdt
  std::uint64_t data_overlap = 0;  // of those, entries that begin before the one before them ends
  std::uint64_t stored_bytes = 0;  // of those, added up
  std::uint64_t own_size = 0;      // entries that give the file's own size: above 0, and no more than is stored
  PartFacts digest;
  PartFacts key;
  bool cut = false;                // past max_entries: only the first ones were looked at

  // The lead holds: the index is what it says, and every entry lies inside its .bdt.
  [[nodiscard]] bool holds() const noexcept {
    return magic && order != ByteOrder::Other && size_holds && salt_in && buckets != 0 && buckets_in == buckets &&
           entries != 0 && !cut && in_bucket == entries && same_hash == 0 && data_in == entries;
  }
  friend constexpr bool operator==(const IndexFacts&, const IndexFacts&) = default;
};

[[nodiscard]] IndexFacts survey_index(std::span<const std::byte> plain, std::uint64_t bdt_bytes,
                                      const IndexLimits& limits = {});

}  // namespace en::dk
