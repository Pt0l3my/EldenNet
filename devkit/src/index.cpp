#include "en/dk/index.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

#include "bignum.hpp"

namespace en::dk {
namespace {

using Bytes = std::span<const std::byte>;

constexpr std::uint64_t kHeaderBytes = 0x1c;  // up to the salt
constexpr std::uint64_t kBucketBytes = 8;
constexpr std::uint64_t kEntryBytes = 40;
constexpr std::uint64_t kDigestBytes = 32;
constexpr std::uint64_t kKeyBytes = 16;
constexpr std::uint64_t kRangeBytes = 16;
constexpr std::uint64_t kStartBlocks = 4;
constexpr std::uint64_t kNone = ~std::uint64_t{0};  // -1, a range's end that says "none"

bool open_block(const PublicKey& key, Bytes index, std::uint64_t block,
                std::array<std::byte, PublicKey::kMaxBlockBytes>& out) noexcept {
  const std::size_t n = key.block_bytes();
  return key.open(index.subspan(static_cast<std::size_t>(block) * n, n), std::span<std::byte>(out).first(n)) &&
         out[0] == std::byte{0};
}

// Numbers of the index in its own byte order. Every read is checked against the end.
class Reader {
 public:
  Reader(Bytes bytes, bool big) noexcept : bytes_(bytes), big_(big) {}

  [[nodiscard]] bool has(std::uint64_t at, std::uint64_t length) const noexcept {
    return at <= bytes_.size() && length <= bytes_.size() - at;
  }
  [[nodiscard]] std::uint64_t number(std::uint64_t at, unsigned length) const noexcept {
    if (!has(at, length)) return 0;
    std::uint64_t v = 0;
    for (unsigned i = 0; i < length; ++i) {
      const std::uint64_t from = big_ ? at + i : at + length - 1 - i;
      v = (v << 8) | std::to_integer<std::uint64_t>(bytes_[static_cast<std::size_t>(from)]);
    }
    return v;
  }
  [[nodiscard]] std::uint32_t u32(std::uint64_t at) const noexcept { return static_cast<std::uint32_t>(number(at, 4)); }
  [[nodiscard]] std::uint64_t u64(std::uint64_t at) const noexcept { return number(at, 8); }

 private:
  Bytes bytes_;
  bool big_;
};

struct Bucket {
  std::uint32_t count = 0;
  std::uint32_t at = 0;
};

// An entry's length by the places of the buckets' entries: each bucket's begin where the one before it ends.
std::uint32_t entry_length(std::vector<Bucket> buckets) {
  std::erase_if(buckets, [](const Bucket& b) { return b.count == 0; });
  std::sort(buckets.begin(), buckets.end(), [](const Bucket& a, const Bucket& b) { return a.at < b.at; });
  std::uint32_t length = 0;
  for (std::size_t i = 0; i + 1 < buckets.size(); ++i) {
    const std::uint32_t distance = buckets[i + 1].at - buckets[i].at;
    if (distance == 0 || distance % buckets[i].count != 0) return 0;
    const std::uint32_t each = distance / buckets[i].count;
    if (length != 0 && each != length) return 0;
    length = each;
  }
  return length;
}

void survey_part(PartFacts& facts, const Reader& r, std::uint64_t at, std::uint64_t head, std::uint64_t stored,
                 std::uint32_t max_ranges) noexcept {
  if (at == 0) return;
  ++facts.present;
  if (!r.has(at, head + 4)) return;
  const std::uint32_t count = r.u32(at + head);
  const std::uint64_t first = at + head + 4;
  if (count > max_ranges || !r.has(first, count * kRangeBytes)) return;
  std::uint64_t empty = 0;
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::uint64_t begin = r.u64(first + i * kRangeBytes);
    const std::uint64_t end = r.u64(first + i * kRangeBytes + 8);
    if (begin == end && (begin == kNone || begin <= stored)) {
      ++empty;
    } else if (begin > end || end > stored) {
      return;
    }
  }
  ++facts.holds;
  facts.ranges += count;
  facts.empty += empty;
}

}  // namespace

PlainIndex::~PlainIndex() { big::wipe(bytes_.data(), bytes_.size()); }

std::uint64_t blocks_opened(const PublicKey& key, Bytes index) noexcept {
  std::array<std::byte, PublicKey::kMaxBlockBytes> out;
  const std::uint64_t blocks = key.block_bytes() == 0 ? 0 : index.size() / key.block_bytes();
  std::uint64_t opened = 0;
  while (opened < blocks && open_block(key, index, opened, out)) ++opened;
  big::wipe(out.data(), out.size());
  return opened;
}

bool opens_start(const PublicKey& key, Bytes index) noexcept {
  const std::size_t n = key.block_bytes();
  if (n == 0 || index.size() < n) return false;
  const std::uint64_t blocks = std::min<std::uint64_t>(index.size() / n, kStartBlocks);
  return blocks_opened(key, index.first(static_cast<std::size_t>(blocks) * n)) == blocks;
}

proto::Expected<PlainIndex, Fault> open_index(const PublicKey& key, Bytes index, const IndexLimits& limits,
                                              StopToken stop) {
  if (index.size() > limits.max_bytes) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0, index.size(), limits.max_bytes}};
  }
  const std::size_t n = key.block_bytes();
  if (n == 0 || index.empty() || index.size() % n != 0) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, index.size(), n}};
  }
  const std::size_t blocks = index.size() / n;
  std::vector<std::byte> plain(blocks * (n - 1));
  std::array<std::byte, PublicKey::kMaxBlockBytes> out;
  std::optional<Fault> fault;
  for (std::size_t i = 0; i < blocks; ++i) {
    if (i % 1024 == 0 && stop.stop()) {
      fault = Fault{FaultKind::Stopped, i, 0, 0};
      break;
    }
    if (!open_block(key, index, i, out)) {
      fault = Fault{FaultKind::NoKey, i, 0, 0};
      break;
    }
    std::copy_n(out.begin() + 1, n - 1, plain.begin() + static_cast<std::ptrdiff_t>(i * (n - 1)));
  }
  big::wipe(out.data(), out.size());
  PlainIndex opened(std::move(plain));  // wiped on every way out
  if (fault) return proto::Unexpected{*fault};
  return opened;
}

IndexFacts survey_index(Bytes plain, std::uint64_t bdt_bytes, const IndexLimits& limits) {
  IndexFacts f;
  if (plain.size() < kHeaderBytes) return f;
  constexpr std::array<char, 4> kMagic = {'B', 'H', 'D', '5'};
  f.magic = std::equal(kMagic.begin(), kMagic.end(), plain.begin(),
                       [](char c, std::byte b) { return static_cast<std::byte>(c) == b; });
  f.order = plain[4] == std::byte{0xff} ? ByteOrder::Little : plain[4] == std::byte{0} ? ByteOrder::Big : ByteOrder::Other;
  const Reader r(plain, f.order == ByteOrder::Big);
  f.version = r.u32(0x08);
  const std::uint64_t size = r.u32(0x0c);
  if (size <= plain.size()) {
    f.tail = plain.size() - size;
    f.size_holds = size >= kHeaderBytes && f.tail < PublicKey::kMaxBlockBytes &&
                   std::all_of(plain.end() - static_cast<std::ptrdiff_t>(f.tail), plain.end(),
                               [](std::byte b) { return b == std::byte{0}; });
  }
  f.buckets = r.u32(0x10);
  const std::uint64_t first = r.u32(0x14);
  f.salt_length = r.u32(0x18);
  if (!r.has(first, f.buckets * kBucketBytes)) return f;

  struct Place {
    std::uint64_t at;
    std::uint64_t length;
  };
  std::vector<Bucket> buckets;
  std::vector<std::uint64_t> hashes;
  std::vector<Place> places;
  buckets.reserve(f.buckets);
  for (std::uint32_t b = 0; b < f.buckets; ++b) {
    const Bucket bucket{r.u32(first + b * kBucketBytes), r.u32(first + b * kBucketBytes + 4)};
    if (!r.has(bucket.at, bucket.count * kEntryBytes)) continue;
    ++f.buckets_in;
    buckets.push_back(bucket);
    for (std::uint32_t i = 0; i < bucket.count; ++i) {
      if (f.entries >= limits.max_entries) {
        f.cut = true;
        break;
      }
      ++f.entries;
      const std::uint64_t at = bucket.at + i * kEntryBytes;
      const std::uint64_t hash = r.u64(at);
      const std::uint64_t stored = r.u32(at + 8);
      const std::uint64_t own = r.u32(at + 12);
      const std::uint64_t data = r.u64(at + 16);
      hashes.push_back(hash);
      f.in_bucket += hash % f.buckets == b ? 1 : 0;
      f.own_size += own != 0 && own <= stored ? 1 : 0;
      if (data <= bdt_bytes && stored <= bdt_bytes - data) {
        ++f.data_in;
        f.stored_bytes += stored;
        places.push_back(Place{data, stored});
      }
      survey_part(f.digest, r, r.u64(at + 24), kDigestBytes, stored, limits.max_ranges);
      survey_part(f.key, r, r.u64(at + 32), kKeyBytes, stored, limits.max_ranges);
    }
    if (f.cut) break;
  }
  f.entry_bytes = entry_length(std::move(buckets));

  std::sort(hashes.begin(), hashes.end());
  for (std::size_t i = 1; i < hashes.size(); ++i) f.same_hash += hashes[i] == hashes[i - 1] ? 1 : 0;
  std::sort(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.at < b.at; });
  for (std::size_t i = 1; i < places.size(); ++i) {
    f.data_overlap += places[i].at - places[i - 1].at < places[i - 1].length ? 1 : 0;
  }
  return f;
}

}  // namespace en::dk
