#include <cstring>
#include <map>
#include <random>

#include <doctest.h>
#include "en/logs/archive.hpp"
#include "lzma_check.hpp"

using namespace en::logs;

namespace {

using Data = std::vector<std::uint8_t>;

Data bytes(std::string_view s) { return Data(s.begin(), s.end()); }

// Packed in pieces of `piece` bytes and read back.
std::optional<Data> round(const Data& data, std::size_t piece) {
  Data packed;
  LzmaEncoder e([&](std::span<const std::uint8_t> b) {
    packed.insert(packed.end(), b.begin(), b.end());
    return true;
  });
  for (std::size_t i = 0; i < data.size(); i += piece) {
    if (!e.write(std::span(data).subspan(i, std::min(piece, data.size() - i)))) return std::nullopt;
  }
  if (!e.finish() || e.packed() != packed.size()) return std::nullopt;
  const auto props = LzmaEncoder::properties();
  return check::unlzma(props, packed, data.size());
}

struct Made {
  Data file;
  std::optional<ArchiveMade> made;
};

// Those named *.jpg are stored.
Made archive(const std::vector<std::pair<std::string, Data>>& files, std::uint64_t written = 133'800'000'000'000'000u) {
  std::vector<ArchiveFile> list;
  for (const auto& [name, data] : files) {
    list.push_back(ArchiveFile{name, written, [&data, at = std::size_t{0}](std::span<std::uint8_t> to) mutable {
                                 const std::size_t n = std::min({to.size(), data.size() - at, std::size_t{70'001}});
                                 if (n != 0) std::memcpy(to.data(), data.data() + at, n);
                                 at += n;
                                 return std::optional<std::size_t>(n);
                               }, name.ends_with(".jpg")});
  }
  Made m;
  m.made = write_7z(list, [&](std::uint64_t at, std::span<const std::uint8_t> b) {
    if (m.file.size() < at + b.size()) m.file.resize(static_cast<std::size_t>(at) + b.size());
    std::copy(b.begin(), b.end(), m.file.begin() + static_cast<std::ptrdiff_t>(at));
    return true;
  });
  return m;
}

std::uint64_t le(const Data& d, std::size_t at, std::size_t n) {
  std::uint64_t v = 0;
  for (std::size_t i = 0; i < n; ++i) v |= std::uint64_t{d.at(at + i)} << (8 * i);
  return v;
}

std::uint32_t crc(std::span<const std::uint8_t> bytes) {  // bit by bit, not the writer's table
  std::uint32_t c = 0xFFFFFFFFu;
  for (const std::uint8_t b : bytes) {
    c ^= b;
    for (int i = 0; i < 8; ++i) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

}  // namespace

TEST_CASE("archive: what goes into an LZMA stream comes out of it, whatever it is and in whatever pieces") {
  std::mt19937 rng(7);
  std::map<std::string, Data> all;
  all["nothing"] = {};
  all["one"] = bytes("x");
  all["three"] = bytes("abc");
  all["same"] = Data(300'000, 'a');
  all["words"] = bytes("ELDENNET gate_open t=1\nELDENNET gate_open t=2\nELDENNET gate_shut t=3\n");
  Data& noise = all["noise"];
  for (int i = 0; i < 200'000; ++i) noise.push_back(static_cast<std::uint8_t>(rng()));
  Data& few = all["few letters"];  // short matches everywhere, near and far
  for (int i = 0; i < 400'000; ++i) few.push_back(static_cast<std::uint8_t>('a' + rng() % 3));
  Data& lines = all["lines"];
  for (int i = 0; i < 20'000; ++i) {
    const std::string l = "ELDENNET call t=" + std::to_string(i * 37) + " job=" + std::to_string(rng() % 5) + " ok=1\n";
    lines.insert(lines.end(), l.begin(), l.end());
  }
  for (const auto& [name, data] : all) {
    CAPTURE(name);
    for (const std::size_t piece : {std::size_t{1} << 20, std::size_t{1000}, std::size_t{273}}) {
      const auto back = round(data, piece);
      REQUIRE(back.has_value());
      CHECK(*back == data);
    }
  }
  CHECK(round(all["words"], 1) == all["words"]);
}

TEST_CASE("archive: a stream longer than what a match reaches back to") {
  std::mt19937 rng(11);
  Data page;  // 900 KB that come again and again: near enough at first, then past the dictionary's 4 MB
  for (int i = 0; i < 900'000; ++i) page.push_back(static_cast<std::uint8_t>(rng() % 64 + 32));
  Data data;
  for (int k = 0; k < 3; ++k) data.insert(data.end(), page.begin(), page.end());
  for (int i = 0; i < 6'000'000; ++i) data.push_back(static_cast<std::uint8_t>(i / 1000 + i % 7));
  for (int k = 0; k < 2; ++k) data.insert(data.end(), page.begin(), page.end());
  const auto back = round(data, 1u << 18);
  REQUIRE(back.has_value());
  CHECK((*back == data));
}

TEST_CASE("archive: the container holds each file's name, time, size and check") {
  const std::vector<std::pair<std::string, Data>> files = {
      {"eldennet.log", bytes("ELDENNET start\n")}, {"empty.log", {}}, {"r\xC3\xA9plies.log", Data(100'000, 'b')}};
  const Made m = archive(files);
  REQUIRE(m.made.has_value());
  CHECK(m.made->bytes == m.file.size());
  CHECK(m.made->unpacked == 100'015);
  CHECK(le(m.file, 0, 8) == 0x04001C27AFBC7A37u);
  const std::span<const std::uint8_t> all(m.file);
  CHECK(le(m.file, 8, 4) == crc(all.subspan(12, 20)));
  const auto packed = static_cast<std::size_t>(le(m.file, 12, 8)), header = static_cast<std::size_t>(le(m.file, 20, 8));
  REQUIRE(32 + packed + header == m.file.size());
  CHECK(le(m.file, 28, 4) == crc(all.subspan(32 + packed, header)));
  const auto props = LzmaEncoder::properties();
  const auto out = check::unlzma(props, all.subspan(32, packed), m.made->unpacked);
  REQUIRE(out.has_value());
  Data want = files[0].second;
  want.insert(want.end(), files[2].second.begin(), files[2].second.end());
  CHECK((*out == want));
  const auto holds = [&](std::initializer_list<int> part) {
    Data p;
    for (const int b : part) p.push_back(static_cast<std::uint8_t>(b));
    const auto h = all.subspan(32 + packed);
    return std::search(h.begin(), h.end(), p.begin(), p.end()) != h.end();
  };
  CHECK(holds({0x0E, 1, 0x40}));                                        // the second is empty
  CHECK(holds({0x0F, 1, 0x80}));                                        // and a file, not a folder
  CHECK(holds({'r', 0, 0xE9, 0, 'p', 0, 'l', 0, 'i', 0, 'e', 0, 's'}));  // UTF-16
  const std::uint32_t first = crc(files[0].second);
  CHECK(holds({0x0A, 1, static_cast<int>(first & 0xFF), static_cast<int>(first >> 8 & 0xFF)}));
}

TEST_CASE("archive: a stored file lies behind the packed ones as it is, each stream with its own files (O265)") {
  Data a(5'000), b(70'003);
  std::mt19937 rng(7);
  for (Data* d : {&a, &b}) {
    for (std::uint8_t& x : *d) x = static_cast<std::uint8_t>(rng());
  }
  const Data log = bytes("ELDENNET start\nELDENNET start\n"), answers = bytes("{\"step\":1}\n");
  const Made m = archive({{"shots/a.jpg", a}, {"eldennet.log", log}, {"shots/b.jpg", b}, {"answers.jsonl", answers}});
  REQUIRE(m.made.has_value());
  CHECK(m.made->bytes == m.file.size());
  CHECK(m.made->unpacked == a.size() + b.size() + log.size() + answers.size());
  const std::span<const std::uint8_t> all(m.file);
  const auto streams = static_cast<std::size_t>(le(m.file, 12, 8)), header = static_cast<std::size_t>(le(m.file, 20, 8));
  REQUIRE(32 + streams + header == m.file.size());
  CHECK(le(m.file, 28, 4) == crc(all.subspan(32 + streams, header)));
  const std::size_t packed = streams - a.size() - b.size();
  const auto out = check::unlzma(LzmaEncoder::properties(), all.subspan(32, packed), log.size() + answers.size());
  REQUIRE(out.has_value());
  Data want = log;
  want.insert(want.end(), answers.begin(), answers.end());
  CHECK((*out == want));
  CHECK(std::equal(a.begin(), a.end(), all.begin() + static_cast<std::ptrdiff_t>(32 + packed)));
  CHECK(std::equal(b.begin(), b.end(), all.begin() + static_cast<std::ptrdiff_t>(32 + packed + a.size())));
  const auto h = all.subspan(32 + streams);
  const auto at = [&](std::initializer_list<int> part) {
    Data p;
    for (const int x : part) p.push_back(static_cast<std::uint8_t>(x));
    return std::search(h.begin(), h.end(), p.begin(), p.end()) - h.begin();
  };
  CHECK(at({0x06, 0, 2, 0x09}) == 2);           // two streams
  CHECK(at({0x07, 0x0B, 2, 0, 1, 0x23}) > 0);   // two folders, LZMA the first
  CHECK(at({1, 1, 0, 0x0C}) > 0);               // Copy the second
  CHECK(at({0x08, 0x0D, 2, 2, 0x09}) > 0);      // two files in each

  // Pictures alone, and one of nothing among them.
  const Made alone = archive({{"a.jpg", a}, {"none.jpg", {}}});
  REQUIRE(alone.made.has_value());
  CHECK(le(alone.file, 12, 8) == a.size());
  CHECK(std::equal(a.begin(), a.end(), alone.file.begin() + 32));
}

TEST_CASE("archive: the newest pictures that fit") {
  const std::vector<Weighed> files = {{40, 10}, {30, 30}, {50, 20}, {10, 5}};
  CHECK((newest_within(files, 1000, 9) == std::vector<bool>{true, true, true, true}));
  CHECK((newest_within(files, 1000, 2) == std::vector<bool>{false, true, true, false}));
  CHECK((newest_within(files, 90, 9) == std::vector<bool>{false, true, true, true}));  // 40 is too large, 10 fits
  CHECK((newest_within(files, 0, 9) == std::vector<bool>{false, false, false, false}));
  CHECK(newest_within({}, 5, 5).empty());
}

TEST_CASE("archive: none of its files has a byte, or there are none") {
  const Made m = archive({{"a.log", {}}, {"b.log", {}}});
  REQUIRE(m.made.has_value());
  CHECK(le(m.file, 12, 8) == 0);
  CHECK(m.file.size() == 32 + le(m.file, 20, 8));
  const Made none = archive({});
  REQUIRE(none.made.has_value());
  CHECK(none.file.size() == 32);
}

TEST_CASE("archive: a disk that takes no more, a stop, and a file that can't be read") {
  const Data data(3'000'000, 'z');
  std::size_t given = 0;
  const auto file = [&] {
    given = 0;
    return ArchiveFile{"a.log", 0, [&](std::span<std::uint8_t> to) {
                         const std::size_t n = std::min(to.size(), data.size() - given);
                         std::memcpy(to.data(), data.data(), n);
                         given += n;
                         return std::optional<std::size_t>(n);
                       }};
  };
  const std::vector<ArchiveFile> one = {file()};
  CHECK_FALSE(write_7z(one, [](std::uint64_t, std::span<const std::uint8_t>) { return false; }).has_value());
  int asked = 0;
  const std::vector<ArchiveFile> two = {file()};
  CHECK_FALSE(write_7z(two, [](std::uint64_t, std::span<const std::uint8_t>) { return true; }, [&] {
                return ++asked == 3;
              }).has_value());
  CHECK(given < data.size());
  int reads = 0;
  const std::vector<ArchiveFile> three = {ArchiveFile{"a.log", 0, [&](std::span<std::uint8_t> to) {
                                                        if (++reads == 2) return std::optional<std::size_t>();
                                                        std::memset(to.data(), 'q', 10);
                                                        return std::optional<std::size_t>(10);
                                                      }}};
  const auto m = write_7z(three, [](std::uint64_t, std::span<const std::uint8_t>) { return true; });
  REQUIRE(m.has_value());
  CHECK(m->unpacked == 10);  // as far as it was read
}

TEST_CASE("archive: what a folder that goes in whole keeps back, by the name alone") {
  for (const char* const never : {"ER0000.sl2", "er0000.SL2", "ER0000.sl2.bak", "ER0000.sl2-before", "ER0000.co2",
                                  "game.dmp", "x.MDMP", "secrets.toml", "Secrets.toml.new", "old.7z", "old.zip",
                                  "a.part"}) {
    CAPTURE(never);
    CHECK(kept_back(never));
  }
  for (const char* const in : {"answers.jsonl", "report.json", "job.toml", "eldennet.log", "step-1.jpg", "notes.txt",
                               "no-secrets.txt", "7z", ""}) {
    CAPTURE(in);
    CHECK_FALSE(kept_back(in));
  }
}

TEST_CASE("archive: a file's name from somebody's words") {
  CHECK(file_stem("EldenNet-p70-compass-2026-12-28") == "EldenNet-p70-compass-2026-12-28");
  CHECK(file_stem("a list: of steps / two") == "a-list-of-steps-two");
  CHECK(file_stem("..\\..\\up") == "up");
  CHECK(file_stem("CON:") == "CON");  // a caller's names begin with ours
  CHECK(file_stem("caf\xC3\xA9 one") == "caf-one");
  CHECK(file_stem(" -. ").empty());
  CHECK(file_stem("").empty());
  CHECK(file_stem(std::string(300, 'x')).size() == 100);
}
