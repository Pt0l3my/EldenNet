#pragma once
// One archive of the game: looking a file up by its path's hash, and reading it (proposal 0013 §3).
//
// A look-up opens only the blocks of the index that it needs: the bucket's row, the bucket's entries up to the one it
// wants, and that entry's digest and key. The rest stays closed, and nothing that was opened is kept: about half a
// dozen blocks, a millisecond. Whoever looks up thousands of paths asks for keep_rows() first.
//
// Never look a file up, or read one, on a thread of the game's, however short it is: it reads the disk.
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "en/dk/aes.hpp"
#include "en/dk/fault.hpp"
#include "en/dk/index.hpp"
#include "en/dk/limits.hpp"
#include "en/dk/rsa.hpp"
#include "en/dk/sha256.hpp"
#include "en/dk/stop.hpp"
#include "en/gal/pe.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

// The number an index knows a file by, from its path inside the game: in small letters, with '/' between the parts and
// one in front, h = 133 h + letter over 64 bits (0013 §9.2). Unsupported for an empty path, or one with anything
// but printable ASCII in it.
[[nodiscard]] proto::Expected<std::uint64_t, Fault> hash_path(std::string_view path) noexcept;

// Part of a file's stored bytes, from `begin` up to `end`.
struct Range {
  std::uint64_t begin = 0;
  std::uint64_t end = 0;
  friend constexpr bool operator==(const Range&, const Range&) = default;
};

// What an index gives to check a file by: SHA-256 over the stored bytes of the ranges, then the index's salt (0013 §9.2).
struct FileDigest {
  Sha256::Digest value{};
  std::vector<Range> ranges;  // those that are not empty
};

// What an index says of one file. It holds the file's own key, which can't be read out of it.
class Entry {
 public:
  [[nodiscard]] unsigned archive() const noexcept { return archive_; }
  [[nodiscard]] std::uint64_t stored() const noexcept { return stored_; }      // bytes in the .bdt
  [[nodiscard]] std::uint64_t own_size() const noexcept { return own_size_; }  // 0 when the index doesn't give it
  [[nodiscard]] bool has_key() const noexcept { return key_.has_value(); }
  [[nodiscard]] std::span<const Range> encrypted() const noexcept { return encrypted_; }
  [[nodiscard]] const std::optional<FileDigest>& digest() const noexcept { return digest_; }

 private:
  friend class Archive;
  Entry() noexcept = default;

  unsigned archive_ = 0;
  std::uint64_t at_ = 0;
  std::uint64_t stored_ = 0;
  std::uint64_t own_size_ = 0;
  std::optional<AesKey> key_;
  std::vector<Range> encrypted_;
  std::optional<FileDigest> digest_;
};

// Where a file's own size came from. Stored files are filled up to a whole block, and most entries don't give the size
// before that.
enum class SizeFrom : std::uint8_t {
  Index,       // the entry gives it
  PackedFile,  // the file is a packed one (dcx.hpp), whose header gives it
  Nowhere,     // neither does: the bytes are all that is stored, and a few at the end may be filling
};

struct FileBytes {
  std::vector<std::byte> bytes;
  SizeFrom size_from = SizeFrom::Nowhere;
};

class OpenRows;  // archive.cpp

class Archive {
 public:
  // The key opens the index's blocks; none for an index that was never encrypted. Checks once what the header says:
  // that its size reaches into the last block with only zeros after it, and that the table of buckets lies inside. The
  // files and the key must outlive the archive. Faults: TooLarge; NoKey, when the first or the last block doesn't open;
  // Malformed, when what they say doesn't hold; Io.
  [[nodiscard]] static proto::Expected<Archive, Fault> open(unsigned number, const gal::ByteSource& index,
                                                            const gal::ByteSource& data, const PublicKey* key,
                                                            const Limits& limits = {});

  [[nodiscard]] unsigned number() const noexcept { return number_; }
  [[nodiscard]] std::uint32_t buckets() const noexcept { return buckets_; }
  [[nodiscard]] std::span<const std::byte> salt() const noexcept { return salt_; }

  // From here on the blocks with the table of buckets and the files' rows stay in memory once a look-up has opened them,
  // until the archive goes, and are wiped then. Room is taken for the whole index. A block that is opened only for a
  // digest or a file's key isn't kept. Called before a second thread looks anything up.
  void keep_rows();

  // NotFound only when the bucket was read whole and holds no such hash. A block that doesn't open, or a number that
  // can't be so, is Damaged: the index is not what it was when it was made, or a tool has changed it. Also TooLarge, Io
  // and Stopped.
  [[nodiscard]] proto::Expected<Entry, Fault> find(std::uint64_t hash, StopToken stop = {}) const;

  // The file as the game packed it, decrypted and without the filling at its end. Faults: TooLarge, Io, Unsupported,
  // Stopped; Damaged, when the entry isn't this archive's or gives more bytes than it stores.
  [[nodiscard]] proto::Expected<FileBytes, Fault> read(const Entry& entry, StopToken stop = {}) const;

  // The file's first bytes, decrypted: enough to see what it is without reading it all. `bytes` of them, or what is
  // stored when that is less; the filling at the end is not taken off.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> read_start(const Entry& entry, std::size_t bytes) const;

  // `bytes` of the file from `at` on, decrypted, or as many as are stored there: one inner file of a large binder, read
  // without the others. Malformed when `at` lies past the end; else the faults of read(), but for Stopped.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> read_piece(const Entry& entry, std::uint64_t at,
                                                                          std::uint64_t bytes) const;

  // read()'s two halves, for a check of the bytes as they are stored.
  [[nodiscard]] proto::Expected<std::vector<std::byte>, Fault> read_stored(const Entry& entry,
                                                                           StopToken stop = {}) const;
  [[nodiscard]] proto::Expected<void, Fault> decrypt(const Entry& entry, std::span<std::byte> stored,
                                                     StopToken stop = {}) const;

 private:
  Archive(unsigned number, const gal::ByteSource& index, const gal::ByteSource& data, const PublicKey* key,
          const Limits& limits) noexcept
      : number_(number), index_(&index), data_(&data), key_(key), limits_(limits) {}

  unsigned number_;
  const gal::ByteSource* index_;
  const gal::ByteSource* data_;
  const PublicKey* key_;
  Limits limits_;
  bool big_ = false;
  std::uint64_t size_ = 0;        // the index's own, in the clear
  std::uint32_t buckets_ = 0;
  std::uint64_t buckets_at_ = 0;
  std::vector<std::byte> salt_;
  std::shared_ptr<OpenRows> rows_;  // none until keep_rows()
};

}  // namespace en::dk
