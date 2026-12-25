#include <doctest.h>

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <thread>

#include "en/dk/archive.hpp"
#include "invented.hpp"

using namespace en::dk;
using invented::Bytes;
using invented::MemoryFile;

namespace {

const invented::Pair& pair() {
  static const invented::Pair p = [] {
    invented::Rng rng(80);
    return invented::Pair(rng, 257);
  }();
  return p;
}

std::uint64_t hash(std::string_view path) {
  const auto h = hash_path(path);
  REQUIRE(h);
  return *h;
}

Archive opened(const MemoryFile& index, const MemoryFile& data, const PublicKey* key, const Limits& limits = {}) {
  auto a = Archive::open(3, index, data, key, limits);
  if (!a) FAIL(describe(a.error()));
  return std::move(*a);
}

// The kind of fault, or none.
template <class T>
std::optional<FaultKind> kind(const en::proto::Expected<T, Fault>& e) {
  return e ? std::nullopt : std::optional(e.error().kind);
}

std::vector<invented::Stored> files(invented::Rng& rng, std::size_t count) {
  std::vector<invented::Stored> out;
  for (std::size_t i = 0; i < count; ++i) {
    invented::Stored f;
    f.path = "/invented/part" + std::to_string(i % 5) + "/file_" + std::to_string(i) + ".bin";
    f.bytes = invented::random_bytes(rng, rng() % 400 + (i == 7 ? 0 : 1));
    f.own_size = i % 3 != 0;
    f.encrypted = i % 4 != 0;
    out.push_back(std::move(f));
  }
  return out;
}

void put(Bytes& b, std::size_t at, std::uint64_t v, unsigned n) {
  for (unsigned i = 0; i < n; ++i) b[at + i] = static_cast<std::byte>((v >> (8 * i)) & 0xff);
}

}  // namespace

TEST_CASE("path: one hash however it is written, and nothing but printable ASCII") {
  // Worked out by hand from h = 133 h + letter: '/' is 47 and 'a' is 97.
  CHECK(hash("/a") == 47u * 133u + 97u);
  CHECK(hash("a") == hash("/a"));
  CHECK(hash("Some\\Folder/File.DCX") == hash("/some/folder/file.dcx"));
  CHECK(hash("/some/file") != hash("/some/files"));
  CHECK(kind(hash_path("")) == FaultKind::Unsupported);
  CHECK(kind(hash_path("/caf\xc3\xa9")) == FaultKind::Unsupported);
  CHECK(kind(hash_path("/a\nb")) == FaultKind::Unsupported);
}

TEST_CASE("archive: every file is found and read back, encrypted or not") {
  invented::Rng rng(81);
  const auto wanted = files(rng, 60);
  for (const bool big : {false, true}) {
    invented::Packed p = invented::pack(rng, wanted, 7);
    p.index.big = big;
    const MemoryFile index(pair().close_all(invented::write(p.index).plain));
    const MemoryFile data(p.data);
    const PublicKey key = pair().key();
    const Archive a = opened(index, data, &key);
    CHECK(a.number() == 3);
    CHECK(a.buckets() == 7);
    CHECK(a.salt().size() == 8);
    for (const invented::Stored& f : wanted) {
      const auto e = a.find(hash(f.path));
      REQUIRE(e);
      CHECK(e->archive() == 3);
      CHECK(e->stored() == (f.bytes.size() + 15) / 16 * 16);
      CHECK(e->own_size() == (f.own_size ? f.bytes.size() : 0));
      CHECK(e->has_key() == f.encrypted);
      REQUIRE(e->digest());
      const auto stored = a.read_stored(*e);
      REQUIRE(stored);
      Sha256 sum;
      sum.add(*stored);
      CHECK(sum.finish() == e->digest()->value);  // the writer's digest is of the stored bytes
      const auto got = a.read(*e);
      REQUIRE(got);
      Bytes expected = f.bytes;
      if (!f.own_size || f.bytes.empty()) {
        CHECK(got->size_from == SizeFrom::Nowhere);
        expected.resize(static_cast<std::size_t>(e->stored()));
      } else {
        CHECK(got->size_from == SizeFrom::Index);
      }
      CHECK(got->bytes == expected);
      expected.resize(static_cast<std::size_t>(e->stored()));
      for (const std::size_t n : {0u, 1u, 16u, 17u, 76u, 5000u}) {  // the first bytes alone
        const auto start = a.read_start(*e, n);
        REQUIRE(start);
        CHECK(*start == Bytes(expected.begin(), expected.begin() + static_cast<std::ptrdiff_t>(
                                                                       std::min(n, expected.size()))));
      }
      for (int i = 0; i < 12; ++i) {  // and any piece of it
        const std::size_t from = rng() % (expected.size() + 1), n = i == 0 ? expected.size() + 9 : rng() % 70;
        const auto piece = a.read_piece(*e, from, n);
        REQUIRE(piece);
        const std::size_t to = std::min(expected.size(), from + n);
        CHECK(*piece == Bytes(expected.begin() + static_cast<std::ptrdiff_t>(from),
                              expected.begin() + static_cast<std::ptrdiff_t>(to)));
      }
      CHECK(kind(a.read_piece(*e, expected.size() + 1, 1)) == FaultKind::Malformed);
    }
    CHECK(kind(a.find(hash("/invented/none"))) == FaultKind::NotFound);
  }
}

TEST_CASE("archive: a packed file's own header gives its size when the index doesn't") {
  invented::Rng rng(82);
  std::vector<invented::Stored> wanted(2);
  wanted[0] = {"/a.dcx", invented::dcx("KRAK", invented::random_bytes(rng, 101), 500), false, true};
  wanted[1] = {"/b.dcx", invented::dcx("KRAK", invented::random_bytes(rng, 101), 500), false, false};
  wanted[1].bytes[0x20] = std::byte{0xff};  // more packed bytes than there are: no size from here
  const invented::Packed p = invented::pack(rng, wanted, 1);
  const MemoryFile index(invented::write(p.index).plain);
  const MemoryFile data(p.data);
  const Archive a = opened(index, data, nullptr);
  const auto one = a.read(*a.find(hash("/a.dcx")));
  REQUIRE(one);
  CHECK(one->size_from == SizeFrom::PackedFile);
  CHECK(one->bytes == wanted[0].bytes);
  const auto two = a.read(*a.find(hash("/b.dcx")));
  REQUIRE(two);
  CHECK(two->size_from == SizeFrom::Nowhere);
  CHECK(two->bytes.size() == 192);
}

TEST_CASE("look-up: a row and entries over a block's end, and a bucket that ends with the index") {
  invented::Rng rng(83);
  const PublicKey key = pair().key();
  std::set<std::size_t> tails;
  bool row_over = false;
  bool entry_over = false;
  for (const std::size_t salt : {0u, 1u, 8u, 9u, 16u, 17u, 24u, 25u}) {  // each moves the parts against the blocks
    invented::IndexSpec s = invented::spec(rng, 60, 40);  // rows from byte 32 on, so row 27 lies over the first end
    s.salt = std::string(salt, 's');
    if (salt % 2 == 0) {
      for (invented::Entry& e : s.entries) e.digest = e.key = false;  // the last bucket is then the index's end
    }
    const invented::WrittenIndex w = invented::write(s);
    const std::size_t rows = w.entries_at - 40 * 8;
    for (std::size_t r = 0; r < 40; ++r) row_over = row_over || (rows + 8 * r) / 255 != (rows + 8 * r + 7) / 255;
    for (std::size_t i = 0; i < 60; ++i) {
      entry_over = entry_over || (w.entries_at + 40 * i) / 255 != (w.entries_at + 40 * i + 39) / 255;
    }
    if (salt % 2 == 0) CHECK(w.plain.size() == w.entries_at + 40 * 60);
    tails.insert(w.plain.size() % 255);
    const MemoryFile index(pair().close_all(w.plain));
    const MemoryFile data(invented::random_bytes(rng, static_cast<std::size_t>(w.bdt_bytes)));
    const Archive a = opened(index, data, &key);
    for (const invented::Entry& e : s.entries) {
      const auto found = a.find(e.hash);
      REQUIRE(found);
      CHECK(found->stored() == e.stored);
      CHECK(found->own_size() == e.own);
      CHECK(found->has_key() == e.key);
      CHECK(found->digest().has_value() == e.digest);
      if (e.digest) CHECK(found->digest()->ranges == std::vector<Range>{{0, e.stored}});
      CHECK(found->encrypted().size() == (e.key ? 1u : 0u));  // the empty range is left out
      CHECK(kind(a.find(e.hash ^ 0x8000000000000000u)) == FaultKind::NotFound);
    }
  }
  CHECK(row_over);
  CHECK(entry_over);
  CHECK(tails.size() > 3);
  // An index whose last block is full, so that nothing follows it.
  for (std::size_t entries = 1; entries < 7; ++entries) {
    invented::IndexSpec s = invented::spec(rng, entries, 3);
    invented::WrittenIndex w = invented::write(s);
    w.plain.resize((w.plain.size() + 254) / 255 * 255);  // zeros, counted as the index's own
    put(w.plain, 0x0c, w.plain.size(), 4);
    const MemoryFile index(pair().close_all(w.plain));
    const MemoryFile data(Bytes(static_cast<std::size_t>(w.bdt_bytes)));
    const Archive a = opened(index, data, &key);
    for (const invented::Entry& e : s.entries) CHECK(a.find(e.hash));
  }
}

TEST_CASE("look-up: it opens a few blocks, never the index") {
  invented::Rng rng(84);
  const invented::IndexSpec s = invented::spec(rng, 500, 72);
  const invented::WrittenIndex w = invented::write(s);
  const MemoryFile index(pair().close_all(w.plain));
  const MemoryFile data(Bytes(static_cast<std::size_t>(w.bdt_bytes)));
  const PublicKey key = pair().key();
  const Archive a = opened(index, data, &key);
  CHECK(index.bytes_read <= 256 * 4 + 28);  // the first and the last block, and the look for one never encrypted
  std::uint64_t most = 0;
  for (std::size_t i = 0; i < s.entries.size(); i += 7) {
    index.bytes_read = 0;
    CHECK(a.find(s.entries[i].hash));
    most = std::max(most, index.bytes_read.load() / 256);
  }
  CHECK(most >= 3);
  CHECK(most <= 12);
  CHECK(index.size() / 256 > 150);
}

TEST_CASE("look-up: rows that are kept are opened once, by however many threads, and files' keys never") {
  invented::Rng rng(86);
  const auto wanted = files(rng, 300);
  const invented::Packed p = invented::pack(rng, wanted, 40);
  const Bytes plain = invented::write(p.index).plain;
  const PublicKey key = pair().key();
  for (const bool closed : {true, false}) {
    CAPTURE(closed);
    const MemoryFile index(closed ? pair().close_all(plain) : plain);
    const MemoryFile data(p.data);
    Archive a = opened(index, data, closed ? &key : nullptr);
    a.keep_rows();
    a.keep_rows();  // twice is as once
    const auto read_all = [&](std::size_t from) {
      std::size_t right = 0;
      for (std::size_t i = 0; i < wanted.size(); ++i) {
        const invented::Stored& f = wanted[(from + i) % wanted.size()];
        const auto e = a.find(*hash_path(f.path));
        const auto got = e ? a.read(*e) : en::proto::Expected<FileBytes, Fault>(en::proto::Unexpected{e.error()});
        right += got && got->bytes.size() >= f.bytes.size() &&
                 std::equal(f.bytes.begin(), f.bytes.end(), got->bytes.begin());
        const auto none = a.find(*hash_path(f.path + "x"));
        right += !none && none.error().kind == FaultKind::NotFound;
      }
      return right;
    };
    std::vector<std::size_t> right(8);
    std::vector<std::thread> threads;
    for (std::size_t t = 0; t < right.size(); ++t) {
      threads.emplace_back([&, t] { right[t] = read_all(t * wanted.size() / 8); });
    }
    for (std::thread& t : threads) t.join();
    for (const std::size_t r : right) CHECK(r == 2 * wanted.size());

    // From here on a path that isn't there costs no reading of the index. A file with a key or a digest does: those
    // blocks weren't kept, but for one that holds rows as well.
    index.bytes_read = 0;
    for (const invented::Stored& f : wanted) CHECK(kind(a.find(hash(f.path + "x"))) == FaultKind::NotFound);
    CHECK(index.bytes_read == 0);
    for (const invented::Stored& f : wanted) CHECK(a.find(hash(f.path)));
    CHECK(index.bytes_read > 0);
  }
}

TEST_CASE("look-up: a block that doesn't open isn't kept, and is asked for again") {
  invented::Rng rng(87);
  const auto wanted = files(rng, 60);
  const invented::Packed p = invented::pack(rng, wanted, 6);
  MemoryFile index(pair().close_all(invented::write(p.index).plain));
  const MemoryFile data(p.data);
  const PublicKey key = pair().key();
  Archive a = opened(index, data, &key);
  a.keep_rows();
  const Bytes good = index.bytes_;
  for (std::size_t block = 1; block + 1 < good.size() / 256; ++block) index.bytes_[block * 256 + 9] ^= std::byte{1};
  std::size_t refused = 0;
  for (const invented::Stored& f : wanted) refused += kind(a.find(hash(f.path))) == FaultKind::Damaged;
  CHECK(refused > 30);
  index.bytes_ = good;
  for (const invented::Stored& f : wanted) CHECK(a.find(hash(f.path)));
}

TEST_CASE("look-up: a damaged block is never taken for a missing file") {
  invented::Rng rng(85);
  const auto wanted = files(rng, 40);
  const invented::Packed p = invented::pack(rng, wanted, 6);
  const Bytes closed = pair().close_all(invented::write(p.index).plain);
  const MemoryFile data(p.data);
  const PublicKey key = pair().key();
  std::size_t refused = 0;
  std::size_t right = 0;
  for (std::size_t block = 0; block < closed.size() / 256; ++block) {
    MemoryFile index(closed);
    const Archive a = opened(index, data, &key);
    index.bytes_[block * 256 + rng() % 256] ^= static_cast<std::byte>(1 + rng() % 255);  // after it was opened
    for (const invented::Stored& f : wanted) {
      const auto e = a.find(hash(f.path));
      if (e) {
        ++right;
        const auto got = a.read(*e);
        REQUIRE(got);
        CHECK(std::equal(f.bytes.begin(), f.bytes.end(), got->bytes.begin()));
      } else {
        ++refused;
        CHECK(e.error().kind == FaultKind::Damaged);
      }
    }
  }
  CHECK(refused > 100);
  CHECK(right > 500);
}

TEST_CASE("look-up: numbers that cannot be so are damage, and the limits hold") {
  invented::Rng rng(86);
  invented::IndexSpec s = invented::spec(rng, 5, 1);
  for (invented::Entry& e : s.entries) e.digest = e.key = true;
  invented::WrittenIndex w = invented::write(s);
  const std::uint64_t wanted = s.entries[0].hash;  // the first entry of the one bucket
  const std::size_t row = w.entries_at - 8;
  const std::size_t entry = w.entries_at;
  const auto part = [&](std::size_t field) {
    std::size_t v = 0;
    for (std::size_t i = 8; i-- != 0;) v = (v << 8) | std::to_integer<std::size_t>(w.plain[entry + field + i]);
    return v;
  };
  const std::size_t digest = part(24);
  const std::size_t file_key = part(32);
  const auto with = [&](std::size_t at, std::uint64_t v, unsigned n, const Limits& limits = {}) {
    Bytes plain = w.plain;
    put(plain, at, v, n);
    const MemoryFile index(std::move(plain));
    const MemoryFile data(Bytes(static_cast<std::size_t>(w.bdt_bytes)));
    return kind(opened(index, data, nullptr, limits).find(wanted));
  };
  const std::uint64_t end = w.plain.size();
  CHECK(with(entry, wanted, 8) == std::nullopt);
  CHECK(with(row, 0xffffffff, 4) == FaultKind::Damaged);                 // more entries than fit
  CHECK(with(row, 0, 4) == FaultKind::NotFound);                         // an empty bucket is no fault
  CHECK(with(row + 4, end - 39, 4) == FaultKind::Damaged);               // entries past the end
  CHECK(with(row, 5, 4, {.index = {}, .max_bucket = 4}) == FaultKind::TooLarge);
  CHECK(with(entry + 8, 0xffffffff, 4) == FaultKind::Damaged);           // stored bytes past the .bdt's end
  CHECK(with(entry + 16, ~std::uint64_t{0}, 8) == FaultKind::Damaged);   // and their place
  for (const std::size_t field : {std::size_t{24}, std::size_t{32}}) {
    CHECK(with(entry + field, ~std::uint64_t{0}, 8) == FaultKind::Damaged);
    CHECK(with(entry + field, end - 8, 8) == FaultKind::Damaged);
  }
  CHECK(with(digest + 32, 4000, 4) == FaultKind::Damaged);               // ranges past the end
  CHECK(with(digest + 32, 5000, 4) == FaultKind::TooLarge);
  CHECK(with(digest + 36 + 8, 0xffffffff, 8) == FaultKind::Damaged);     // a range past the file
  CHECK(with(digest + 36, s.entries[0].stored + 1, 8) == FaultKind::Damaged);  // one that ends before it begins
  CHECK(with(file_key + 20 + 8, 0xffffffff, 8) == FaultKind::Damaged);
  // Ranges of a key that lie on each other.
  put(w.plain, file_key + 20 + 8, s.entries[0].stored, 8);
  CHECK(with(entry, wanted, 8) == std::nullopt);
  put(w.plain, file_key + 36, 0, 8);
  CHECK(with(file_key + 36 + 8, s.entries[0].stored, 8) == FaultKind::Damaged);

  // A hash that belongs in another bucket.
  invented::IndexSpec two = invented::spec(rng, 8, 2);
  const invented::WrittenIndex v = invented::write(two);
  Bytes plain = v.plain;
  const auto even = std::find_if(two.entries.begin(), two.entries.end(), [](const auto& e) { return e.hash % 2 == 0; });
  REQUIRE(even != two.entries.end());
  plain[v.entries_at] ^= std::byte{1};
  const MemoryFile index(std::move(plain));
  const MemoryFile data(Bytes(static_cast<std::size_t>(v.bdt_bytes)));
  CHECK(kind(opened(index, data, nullptr).find(even->hash)) == FaultKind::Damaged);
}

TEST_CASE("open: what the header says is checked before any look-up") {
  invented::Rng rng(87);
  const invented::WrittenIndex w = invented::write(invented::spec(rng, 9, 3));
  const MemoryFile data(Bytes(static_cast<std::size_t>(w.bdt_bytes)));
  const PublicKey key = pair().key();
  const auto with = [&](std::size_t at, std::uint64_t v, unsigned n, const Limits& limits = {}) {
    Bytes plain = w.plain;
    put(plain, at, v, n);
    const MemoryFile clear(plain);
    const MemoryFile closed(pair().close_all(plain));
    const auto one = kind(Archive::open(0, clear, data, nullptr, limits));
    CHECK(kind(Archive::open(0, closed, data, &key, limits)) == one);
    return one;
  };
  const std::uint64_t end = w.plain.size();
  CHECK(with(0, 'B', 1) == std::nullopt);
  CHECK(with(0, 'C', 1) == FaultKind::Malformed);
  CHECK(with(4, 7, 1) == FaultKind::Malformed);
  CHECK(with(0x0c, 0, 4) == FaultKind::Malformed);
  CHECK(with(0x0c, end + 300, 4) == FaultKind::Malformed);
  CHECK(with(0x0c, end - 300, 4) == FaultKind::Malformed);
  CHECK(with(0x10, 0, 4) == FaultKind::Malformed);
  CHECK(with(0x10, 0xffffffff, 4) == FaultKind::Malformed);
  CHECK(with(0x14, end - 23, 4) == FaultKind::Malformed);
  CHECK(with(0x14, 0xffffffff, 4) == FaultKind::Malformed);
  CHECK(with(0x18, 0xffffffff, 4) == FaultKind::Malformed);
  CHECK(with(0x18, 257, 4) == FaultKind::Malformed);
  CHECK(with(0, 'B', 1, {.index = {.max_bytes = 100}}) == FaultKind::TooLarge);

  const Bytes closed = pair().close_all(w.plain);
  const auto cut = [&](std::size_t length) {
    return kind(Archive::open(0, MemoryFile(Bytes(closed.begin(), closed.begin() + static_cast<std::ptrdiff_t>(length))),
                              data, &key));
  };
  CHECK(cut(closed.size() - 256) == FaultKind::Malformed);  // a block short
  CHECK(cut(closed.size() - 1) == FaultKind::Malformed);
  CHECK(cut(0) == FaultKind::Malformed);
  MemoryFile last(closed);
  last.bytes_[closed.size() - 128] ^= std::byte{4};
  CHECK(kind(Archive::open(0, last, data, &key)) == FaultKind::NoKey);
  last.fails = true;
  CHECK(kind(Archive::open(0, last, data, &key)) == FaultKind::Io);
  invented::Rng other_rng(88);
  const PublicKey other = invented::Pair(other_rng, 257).key();
  CHECK(kind(Archive::open(0, MemoryFile(closed), data, &other)) == FaultKind::NoKey);
}

TEST_CASE("read: limits, stops and failing disks") {
  invented::Rng rng(89);
  std::vector<invented::Stored> wanted = {{"/big", invented::random_bytes(rng, (3u << 20) + 5), true, true}};
  invented::Packed p = invented::pack(rng, wanted, 1);
  const MemoryFile index(invented::write(p.index).plain);
  MemoryFile data(p.data);
  const Archive a = opened(index, data, nullptr);
  const auto e = a.find(hash("/big"));
  REQUIRE(e);
  const auto got = a.read(*e);
  REQUIRE(got);
  CHECK(got->bytes == wanted[0].bytes);
  CHECK(data.reads == 4);  // a look at the stop token in between

  struct Count {
    mutable int left;
  };
  for (int left = 0; left < 7; ++left) {
    const Count count{left};
    const StopToken stop([](const void* c) noexcept { return static_cast<const Count*>(c)->left-- == 0; }, &count);
    CHECK(kind(a.read(*e, stop)) == FaultKind::Stopped);
  }
  const StopToken now([](const void*) noexcept { return true; }, nullptr);
  CHECK(kind(a.find(hash("/big"), now)) == FaultKind::Stopped);

  CHECK(kind(opened(index, data, nullptr, {.index = {}, .max_stored = 1000}).read(*e)) == FaultKind::TooLarge);
  auto other = Archive::open(4, index, data, nullptr);
  REQUIRE(other);
  CHECK(kind(other->read(*e)) == FaultKind::Damaged);  // another archive's entry
  data.fails = true;
  CHECK(kind(a.read(*e)) == FaultKind::Io);
  data.fails = false;
  data.bytes_.resize(100);  // cut while it was open
  CHECK(kind(a.read(*e)) == FaultKind::Damaged);

  // A range that is no whole number of blocks, and an entry that gives more bytes than it stores.
  p.index.entries[0].key_ranges = {{0, 17}};
  const MemoryFile odd(invented::write(p.index).plain);
  const MemoryFile whole(p.data);
  const Archive b = opened(odd, whole, nullptr);
  CHECK(kind(b.read(*b.find(hash("/big")))) == FaultKind::Unsupported);
  p.index.entries[0].key_ranges = {{0, 16}};
  p.index.entries[0].own = p.index.entries[0].stored + 1;
  const MemoryFile more(invented::write(p.index).plain);
  const Archive c = opened(more, whole, nullptr);
  CHECK(kind(c.read(*c.find(hash("/big")))) == FaultKind::Damaged);
}
