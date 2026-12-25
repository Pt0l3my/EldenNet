#include "en/dk/archive.hpp"

#include <algorithm>
#include <atomic>
#include <utility>

#include "bignum.hpp"
#include "en/dk/dcx.hpp"
#include "index_format.hpp"

namespace en::dk {

// The blocks of one index that look-ups opened, in the clear, each from when it is first needed. Several threads may ask
// and put at once: a block is there for all of them, or for none. Wiped when it goes.
class OpenRows {
 public:
  // `blocks` blocks of `clear` bytes.
  OpenRows(std::size_t blocks, std::size_t clear)
      : clear_(clear), bytes_(blocks * clear), state_(std::make_unique<std::atomic<std::uint8_t>[]>(blocks)) {}
  OpenRows(const OpenRows&) = delete;
  OpenRows& operator=(const OpenRows&) = delete;
  ~OpenRows() { big::wipe(bytes_.data(), bytes_.size()); }

  [[nodiscard]] bool take(std::uint64_t block, std::size_t from, std::span<std::byte> out) const noexcept {
    if (state_[block].load(std::memory_order_acquire) != kThere) return false;
    std::copy_n(place(block) + static_cast<std::ptrdiff_t>(from), out.size(), out.begin());
    return true;
  }
  void put(std::uint64_t block, std::span<const std::byte> clear) noexcept {
    std::uint8_t none = kNone;
    if (!state_[block].compare_exchange_strong(none, kComing, std::memory_order_relaxed)) return;
    std::copy(clear.begin(), clear.end(), bytes_.begin() + static_cast<std::ptrdiff_t>(block * clear_));
    state_[block].store(kThere, std::memory_order_release);
  }

 private:
  static constexpr std::uint8_t kNone = 0, kComing = 1, kThere = 2;
  [[nodiscard]] std::vector<std::byte>::const_iterator place(std::uint64_t block) const noexcept {
    return bytes_.begin() + static_cast<std::ptrdiff_t>(block * clear_);
  }

  std::size_t clear_;
  std::vector<std::byte> bytes_;
  std::unique_ptr<std::atomic<std::uint8_t>[]> state_;
};

namespace {

constexpr std::size_t kPiece = 1u << 20;     // between two looks at the stop token
constexpr std::uint64_t kClearBlock = 256;   // read at a time from an index that was never encrypted
constexpr std::uint32_t kMaxSalt = 256;

// What becomes of a block that was opened: Row for the table of buckets and the files' rows, which look-ups need again
// and again, Part for a digest's or a key's place.
enum class Of : std::uint8_t { Row, Part };

// An index's bytes in the clear, opened a block at a time. Only the last block is kept here, and it is wiped at the end:
// it may hold files' keys. `rows`, when there is one, keeps the blocks of the rows.
class Blocks {
 public:
  Blocks(const gal::ByteSource& index, const PublicKey* key, OpenRows* rows = nullptr) noexcept
      : index_(index), key_(key), rows_(rows), closed_(key == nullptr ? kClearBlock : key->block_bytes()),
        clear_(key == nullptr ? kClearBlock : key->block_bytes() - 1) {}
  Blocks(const Blocks&) = delete;
  Blocks& operator=(const Blocks&) = delete;
  ~Blocks() { big::wipe(plain_.data(), plain_.size()); }

  // The bytes that all its blocks hold.
  [[nodiscard]] std::uint64_t bytes() const noexcept {
    return key_ == nullptr ? index_.size() : index_.size() / closed_ * clear_;
  }

  // Fills `out` from `at`, over as many blocks as it takes. Damaged past the end; NoKey for a block that doesn't open.
  [[nodiscard]] proto::Expected<void, Fault> read(std::uint64_t at, std::span<std::byte> out, Of of = Of::Part) {
    if (at > bytes() || out.size() > bytes() - at) {
      return proto::Unexpected{Fault{FaultKind::Damaged, at, out.size(), bytes()}};
    }
    const std::size_t skipped = key_ == nullptr ? 0 : 1;  // the zero that every opened block begins with
    while (!out.empty()) {
      const std::uint64_t block = at / clear_;
      const std::size_t from = static_cast<std::size_t>(at % clear_);
      const std::size_t take = std::min(out.size(), static_cast<std::size_t>(clear_) - from);
      if (rows_ == nullptr || !rows_->take(block, from, out.first(take))) {
        if (const auto opened = open(block); !opened) return opened;
        std::copy_n(plain_.begin() + static_cast<std::ptrdiff_t>(skipped + from), take, out.begin());
        if (rows_ != nullptr && of == Of::Row) {
          const auto length = static_cast<std::size_t>(std::min(clear_, bytes() - block * clear_));
          rows_->put(block, std::span<const std::byte>(plain_).subspan(skipped, length));
        }
      }
      out = out.subspan(take);
      at += take;
    }
    return {};
  }

 private:
  proto::Expected<void, Fault> open(std::uint64_t block) {
    if (block == open_) return {};
    open_ = format::kNone;
    const std::uint64_t from = block * closed_;
    const std::size_t length = static_cast<std::size_t>(std::min(closed_, index_.size() - from));
    std::array<std::byte, PublicKey::kMaxBlockBytes> stored;
    const std::span<std::byte> in = std::span<std::byte>(key_ == nullptr ? plain_ : stored).first(length);
    if (!index_.read(from, in)) return proto::Unexpected{Fault{FaultKind::Io, from, length, 0}};
    if (key_ != nullptr && (!key_->open(in, std::span<std::byte>(plain_).first(length)) || plain_[0] != std::byte{0})) {
      return proto::Unexpected{Fault{FaultKind::NoKey, block, 0, 0}};
    }
    open_ = block;
    return {};
  }

  const gal::ByteSource& index_;
  const PublicKey* key_;
  OpenRows* rows_;
  std::uint64_t closed_;  // bytes of a block in the file
  std::uint64_t clear_;   // bytes that it holds
  std::uint64_t open_ = format::kNone;
  std::array<std::byte, PublicKey::kMaxBlockBytes> plain_{};
};

std::uint64_t read_number(std::span<const std::byte> bytes, bool big) noexcept {
  std::uint64_t v = 0;
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    v = (v << 8) | std::to_integer<std::uint64_t>(bytes[big ? i : bytes.size() - 1 - i]);
  }
  return v;
}

// A look-up's faults: after the archive was opened with its key, a block that doesn't open is damage.
Fault damaged(Fault fault) noexcept {
  if (fault.kind == FaultKind::NoKey) fault.kind = FaultKind::Damaged;
  return fault;
}

// A digest's or a key's place: `head` bytes of its own, then the count of its ranges and the ranges. A key's ranges may
// not lie on each other (`once`): the same bytes would be decrypted twice.
proto::Expected<std::vector<Range>, Fault> read_part(Blocks& blocks, std::uint64_t at, std::uint64_t size, bool big,
                                                     std::span<std::byte> head, std::uint64_t stored,
                                                     std::uint32_t max_ranges, bool once) {
  using format::kRangeBytes;
  std::array<std::byte, 4> four;
  if (at > size || head.size() + four.size() > size - at) {
    return proto::Unexpected{Fault{FaultKind::Damaged, at, head.size() + four.size(), size}};
  }
  if (const auto r = blocks.read(at, head); !r) return proto::Unexpected{r.error()};
  if (const auto r = blocks.read(at + head.size(), four); !r) return proto::Unexpected{r.error()};
  const std::uint64_t count = read_number(four, big);
  const std::uint64_t first = at + head.size() + four.size();
  if (count > max_ranges) return proto::Unexpected{Fault{FaultKind::TooLarge, at, count, max_ranges}};
  if (count * kRangeBytes > size - first) {
    return proto::Unexpected{Fault{FaultKind::Damaged, first, count * kRangeBytes, size}};
  }
  std::vector<Range> ranges;
  std::uint64_t covered = 0;
  for (std::uint64_t i = 0; i < count; ++i) {
    std::array<std::byte, kRangeBytes> both;
    if (const auto r = blocks.read(first + i * kRangeBytes, both); !r) return proto::Unexpected{r.error()};
    const Range range{read_number(std::span(both).first<8>(), big), read_number(std::span(both).last<8>(), big)};
    if (range.begin == range.end && (range.begin == format::kNone || range.begin <= stored)) continue;
    if (range.begin > range.end || range.end > stored) {
      return proto::Unexpected{Fault{FaultKind::Damaged, first + i * kRangeBytes, range.end, stored}};
    }
    covered += range.end - range.begin;
    if (once && covered > stored) {
      return proto::Unexpected{Fault{FaultKind::Damaged, first + i * kRangeBytes, covered, stored}};
    }
    ranges.push_back(range);
  }
  return ranges;
}

}  // namespace

proto::Expected<std::uint64_t, Fault> hash_path(std::string_view path) noexcept {
  constexpr std::uint64_t kStep = 133;
  if (path.empty()) return proto::Unexpected{Fault{FaultKind::Unsupported, 0, 0, 0}};
  std::uint64_t h = path[0] == '/' || path[0] == '\\' ? 0 : '/';
  for (std::size_t i = 0; i < path.size(); ++i) {
    char c = path[i];
    if (c < 0x20 || c > 0x7e) {
      return proto::Unexpected{Fault{FaultKind::Unsupported, i, static_cast<unsigned char>(c), 0}};
    }
    if (c == '\\') c = '/';
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    h = h * kStep + static_cast<unsigned char>(c);
  }
  return h;
}

proto::Expected<Archive, Fault> Archive::open(unsigned number_of, const gal::ByteSource& index,
                                              const gal::ByteSource& data, const PublicKey* key, const Limits& limits) {
  using namespace format;
  if (index.size() > limits.index.max_bytes) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0, index.size(), limits.index.max_bytes}};
  }
  const std::uint64_t closed = key == nullptr ? 1 : key->block_bytes();
  if (closed == 0 || index.size() < kHeaderBytes || index.size() % closed != 0) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, index.size(), closed}};
  }
  Blocks blocks(index, key);
  std::array<std::byte, kHeaderBytes> head;
  if (const auto r = blocks.read(0, head); !r) return proto::Unexpected{r.error()};
  if (!std::equal(kIndexMagic.begin(), kIndexMagic.end(), head.begin(),
                  [](char c, std::byte b) { return static_cast<std::byte>(c) == b; })) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, 0, 0}};
  }
  if (head[4] != std::byte{0xff} && head[4] != std::byte{0}) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 4, std::to_integer<std::uint64_t>(head[4]), 0}};
  }
  Archive a(number_of, index, data, key, limits);
  a.big_ = head[4] == std::byte{0};
  const auto u32 = [&](std::size_t at) { return read_number(std::span(head).subspan(at, 4), a.big_); };
  a.size_ = u32(0x0c);
  a.buckets_ = static_cast<std::uint32_t>(u32(0x10));
  a.buckets_at_ = u32(0x14);
  const std::uint64_t salt = u32(0x18);
  const std::uint64_t all = blocks.bytes();
  const std::uint64_t most_after = key == nullptr ? 0 : closed - 2;  // zeros that fill the last block
  if (a.size_ < kHeaderBytes || a.size_ > all || all - a.size_ > most_after) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0x0c, a.size_, all}};
  }
  if (a.buckets_ == 0 || a.buckets_at_ > a.size_ || a.buckets_ * kBucketBytes > a.size_ - a.buckets_at_) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0x10, a.buckets_, a.size_}};
  }
  if (salt > kMaxSalt || salt > a.size_ - kHeaderBytes) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0x18, salt, kMaxSalt}};
  }
  a.salt_.resize(static_cast<std::size_t>(salt));
  if (const auto r = blocks.read(kHeaderBytes, a.salt_); !r) return proto::Unexpected{r.error()};
  // The last block, which has to open too: a file that was cut or written over differs there first.
  std::vector<std::byte> after(static_cast<std::size_t>(all - a.size_));
  std::array<std::byte, 1> end;
  if (const auto r = blocks.read(all - 1, end); !r) return proto::Unexpected{r.error()};
  if (const auto r = blocks.read(a.size_, after); !r) return proto::Unexpected{r.error()};
  if (std::any_of(after.begin(), after.end(), [](std::byte b) { return b != std::byte{0}; })) {
    return proto::Unexpected{Fault{FaultKind::Malformed, a.size_, after.size(), 0}};
  }
  return a;
}

void Archive::keep_rows() {
  if (rows_ != nullptr) return;
  const std::uint64_t closed = key_ == nullptr ? kClearBlock : key_->block_bytes();
  const std::uint64_t clear = key_ == nullptr ? kClearBlock : closed - 1;
  rows_ = std::make_shared<OpenRows>(static_cast<std::size_t>((index_->size() + closed - 1) / closed),
                                     static_cast<std::size_t>(clear));
}

proto::Expected<Entry, Fault> Archive::find(std::uint64_t hash, StopToken stop) const {
  using namespace format;
  Blocks blocks(*index_, key_, rows_.get());
  const auto fail = [](const Fault& fault) { return proto::Unexpected{damaged(fault)}; };
  std::array<std::byte, kBucketBytes> row;
  const std::uint64_t row_at = buckets_at_ + hash % buckets_ * kBucketBytes;
  if (const auto r = blocks.read(row_at, row, Of::Row); !r) return fail(r.error());
  const std::uint64_t count = read_number(std::span(row).first<4>(), big_);
  const std::uint64_t first = read_number(std::span(row).last<4>(), big_);
  if (first > size_ || count * kEntryBytes > size_ - first) return fail({FaultKind::Damaged, row_at, first, size_});
  if (count > limits_.max_bucket) return fail({FaultKind::TooLarge, row_at, count, limits_.max_bucket});
  std::array<std::byte, kEntryBytes> raw;
  const auto field = [&](std::size_t at, std::size_t length) {
    return read_number(std::span(raw).subspan(at, length), big_);
  };
  for (std::uint64_t i = 0; i < count; ++i) {
    if (stop.stop()) return fail({FaultKind::Stopped, i, 0, 0});
    const std::uint64_t at = first + i * kEntryBytes;
    if (const auto r = blocks.read(at, raw, Of::Row); !r) return fail(r.error());
    const std::uint64_t found = field(0, 8);
    if (found % buckets_ != hash % buckets_) return fail({FaultKind::Damaged, at, found % buckets_, buckets_});
    if (found != hash) continue;

    Entry e;
    e.archive_ = number_;
    e.stored_ = field(8, 4);
    e.own_size_ = field(12, 4);
    e.at_ = field(16, 8);
    if (e.at_ > data_->size() || e.stored_ > data_->size() - e.at_) {
      return fail({FaultKind::Damaged, at + 16, e.at_, data_->size()});
    }
    if (const std::uint64_t digest_at = field(24, 8); digest_at != 0) {
      FileDigest digest;
      auto ranges = read_part(blocks, digest_at, size_, big_, digest.value, e.stored_, limits_.index.max_ranges, false);
      if (!ranges) return fail(ranges.error());
      digest.ranges = std::move(*ranges);
      e.digest_ = std::move(digest);
    }
    if (const std::uint64_t key_at = field(32, 8); key_at != 0) {
      std::array<std::byte, AesKey::kBytes> key;
      auto ranges = read_part(blocks, key_at, size_, big_, key, e.stored_, limits_.index.max_ranges, true);
      if (ranges) e.key_.emplace(key);
      big::wipe(key.data(), key.size());
      if (!ranges) return fail(ranges.error());
      e.encrypted_ = std::move(*ranges);
    }
    return e;
  }
  return fail({FaultKind::NotFound, 0, 0, 0});
}

proto::Expected<std::vector<std::byte>, Fault> Archive::read_stored(const Entry& entry, StopToken stop) const {
  if (entry.stored_ > limits_.max_stored) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0, entry.stored_, limits_.max_stored}};
  }
  if (entry.archive_ != number_ || entry.at_ > data_->size() || entry.stored_ > data_->size() - entry.at_) {
    return proto::Unexpected{Fault{FaultKind::Damaged, entry.at_, entry.stored_, data_->size()}};
  }
  std::vector<std::byte> bytes(static_cast<std::size_t>(entry.stored_));
  for (std::size_t at = 0; at < bytes.size(); at += kPiece) {
    if (stop.stop()) return proto::Unexpected{Fault{FaultKind::Stopped, at, 0, 0}};
    const std::span<std::byte> piece = std::span(bytes).subspan(at, std::min(kPiece, bytes.size() - at));
    if (!data_->read(entry.at_ + at, piece)) {
      return proto::Unexpected{Fault{FaultKind::Io, entry.at_ + at, piece.size(), 0}};
    }
  }
  return bytes;
}

proto::Expected<void, Fault> Archive::decrypt(const Entry& entry, std::span<std::byte> stored, StopToken stop) const {
  if (stored.size() != entry.stored_) {
    return proto::Unexpected{Fault{FaultKind::Malformed, 0, stored.size(), entry.stored_}};
  }
  for (const Range& range : entry.encrypted_) {
    std::span<std::byte> part =
        stored.subspan(static_cast<std::size_t>(range.begin), static_cast<std::size_t>(range.end - range.begin));
    if (part.size() % AesKey::kBytes != 0) {
      return proto::Unexpected{Fault{FaultKind::Unsupported, range.begin, part.size(), AesKey::kBytes}};
    }
    while (!part.empty()) {
      if (stop.stop()) return proto::Unexpected{Fault{FaultKind::Stopped, range.begin, 0, 0}};
      const std::size_t take = std::min(part.size(), kPiece);
      if (!entry.key_->decrypt(part.first(take))) {
        return proto::Unexpected{Fault{FaultKind::Unsupported, range.begin, take, AesKey::kBytes}};
      }
      part = part.subspan(take);
    }
  }
  return {};
}

proto::Expected<std::vector<std::byte>, Fault> Archive::read_start(const Entry& entry, std::size_t bytes) const {
  return read_piece(entry, 0, bytes);
}

proto::Expected<std::vector<std::byte>, Fault> Archive::read_piece(const Entry& entry, std::uint64_t at,
                                                                   std::uint64_t bytes) const {
  if (entry.archive_ != number_ || entry.at_ > data_->size() || entry.stored_ > data_->size() - entry.at_) {
    return proto::Unexpected{Fault{FaultKind::Damaged, entry.at_, entry.stored_, data_->size()}};
  }
  if (at > entry.stored_) return proto::Unexpected{Fault{FaultKind::Malformed, 0, at, entry.stored_}};
  const std::uint64_t end = at + std::min(bytes, entry.stored_ - at);
  if (end - at > limits_.max_stored) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, at, end - at, limits_.max_stored}};
  }
  // Where an encrypted range touches what is wanted, it is read from the start of its first block touched to the end
  // of its last.
  constexpr std::uint64_t kBlock = AesKey::kBytes;
  const auto touches = [&](const Range& r) { return r.begin < end && r.end > at; };
  const auto blocks = [&](const Range& r) {
    return Range{r.begin + (std::max(at, r.begin) - r.begin) / kBlock * kBlock,
                 r.begin + (std::min(end, r.end) - r.begin + kBlock - 1) / kBlock * kBlock};
  };
  std::uint64_t low = at, high = end;
  for (const Range& r : entry.encrypted_) {
    if (!touches(r)) continue;
    if ((r.end - r.begin) % kBlock != 0) {
      return proto::Unexpected{Fault{FaultKind::Unsupported, r.begin, r.end - r.begin, kBlock}};
    }
    low = std::min(low, blocks(r).begin);
    high = std::max(high, blocks(r).end);
  }
  std::vector<std::byte> out(static_cast<std::size_t>(high - low));
  if (!data_->read(entry.at_ + low, out)) {
    return proto::Unexpected{Fault{FaultKind::Io, entry.at_ + low, out.size(), 0}};
  }
  for (const Range& r : entry.encrypted_) {
    if (!touches(r)) continue;
    const Range part = blocks(r);
    if (!entry.key_->decrypt(std::span(out).subspan(static_cast<std::size_t>(part.begin - low),
                                                    static_cast<std::size_t>(part.end - part.begin)))) {
      return proto::Unexpected{Fault{FaultKind::Unsupported, part.begin, part.end - part.begin, kBlock}};
    }
  }
  out.resize(static_cast<std::size_t>(end - low));
  out.erase(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(at - low));
  return out;
}

proto::Expected<FileBytes, Fault> Archive::read(const Entry& entry, StopToken stop) const {
  if (entry.own_size_ > entry.stored_) {
    return proto::Unexpected{Fault{FaultKind::Damaged, 0, entry.own_size_, entry.stored_}};
  }
  auto bytes = read_stored(entry, stop);
  if (!bytes) return proto::Unexpected{bytes.error()};
  if (const auto r = decrypt(entry, *bytes, stop); !r) return proto::Unexpected{r.error()};
  FileBytes file{std::move(*bytes), SizeFrom::Nowhere};
  if (entry.own_size_ != 0) {
    file.bytes.resize(static_cast<std::size_t>(entry.own_size_));
    file.size_from = SizeFrom::Index;
  } else if (const auto header = read_dcx_header(file.bytes)) {
    file.bytes.resize(static_cast<std::size_t>(header->file_bytes()));
    file.size_from = SizeFrom::PackedFile;
  }
  return file;
}

}  // namespace en::dk
