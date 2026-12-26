// A zip file read (zip.hpp): what our own packer writes, and every way another file may lie about itself.
#include "en/launcher/zip.hpp"

#include <doctest.h>

#include <map>

#include "support.hpp"
#include "zip_file.hpp"

namespace fs = std::filesystem;
using namespace en::launcher;
using en::launcher::test::In;
using en::launcher::test::TempDir;
using en::launcher::test::write_file;
using en::launcher::test::zip_of;
using zip::Fault;

namespace {

std::string from_hex(std::string_view h) {
  const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
  std::string out;
  for (std::size_t i = 0; i + 1 < h.size(); i += 2) out += static_cast<char>(digit(h[i]) * 16 + digit(h[i + 1]));
  return out;
}

// What the packed text below was made of.
std::string lines() {
  static constexpr const char* kOf[] = {"the well", "a gate", "the long road"};
  std::uint32_t x = 7;
  std::string out;
  for (int i = 0; i < 160; ++i) {
    x = (x * 1103515245u + 12345u) & 0x7FFFFFFFu;
    out += "line " + std::to_string(x % 97) + " of " + kOf[x / 97 % 3] + "\n";
  }
  return out;
}
// Packed by zlib at its highest level: one block with code words of its own.
constexpr std::string_view kLines =
    "95565b6ec3300cfbdf297284f8213f8e13605937206880a1c0ae3f14ddd0382413f757b1158922292f5fd7791887f563b87d"
    "cec3cfbc2c6fcb3de4dc3d360d97e9363f22b9e2a932ee4f05bf8f44f77f6f59af97e17b9ddeff1226f1c14c7c48517c0801"
    "6b8b2abd4f7838f13eda43eca2c5fd4d02a6ec3492bad3a8ba571f3cccaa90226a3844b519991c402108a8bc72f0417d2859"
    "dd8012433cea70c36391d16582bceac403a99daa54e690a426b25234cf8a01b1a872aaea5fd51940d2854821e70eda97aca4"
    "b0bdf840ac99ed3ee009ed1c11a3abb4aaa619e946845085c4b24175768af166b4c6fdb121176b1728181405195a5eea00f2"
    "b2a613e098800051fa8b3ba5f3061f7f649fe7baf60473035a18b250258c63f7d1a2e4f95410dd5b0d99881d484b51699d32"
    "90a43863e10563afc05824a7f29d8a7c7b797fa01d3f28df68a81eea1c897b360469df849ccfca3743ccfc2fcd130bcc2187"
    "ee9d5f996e85dbee4eb15d88ef3f108227faf56a13a113d743ff3a3344baec2b3749582ecc93190353c79663880640cfc874"
    "0c1a4d1001b63a60ab11748a91d1b09769ec193d2b9e196d56f6e288a0e45bafeb95ed4883813da548ccb7777f01";
// "well, well, well, well", packed with the fixed code words.
constexpr std::string_view kFixed = "2b4fcdc9d15128472301";

struct Got {
  Fault fault = Fault::None;
  std::string bytes;
};
Got inflate(const std::string& packed, std::uint64_t most = 1u << 20, std::size_t piece = 5) {
  Got g;
  std::size_t at = 0;
  g.fault = zip::inflate(
      [&](std::span<std::uint8_t> to) {
        const std::size_t n = std::min({piece, to.size(), packed.size() - at});
        std::copy_n(packed.begin() + static_cast<std::ptrdiff_t>(at), n, to.begin());
        at += n;
        return n;
      },
      [&](std::span<const std::uint8_t> p) {
        g.bytes.append(p.begin(), p.end());
        return true;
      },
      most);
  return g;
}

struct Bits {
  std::string out;
  int held = 0;
  void put(std::uint32_t v, int n) {  // the lowest bit first, as every number but a code word
    for (int i = 0; i < n; ++i) {
      if (held == 0) out += '\0';
      out.back() = static_cast<char>(static_cast<std::uint8_t>(out.back()) | ((v >> i & 1u) << held));
      held = (held + 1) % 8;
    }
  }
  void word(std::uint32_t v, int n) {  // a code word: its highest bit first
    for (int i = n; i-- > 0;) put(v >> i & 1u, 1);
  }
  void stored(const std::string& bytes, bool last) {
    put(last ? 1 : 0, 1);
    put(0, 2);
    held = 0;
    const auto n = static_cast<std::uint32_t>(bytes.size());
    for (const std::uint32_t v : {n, n ^ 0xFFFFu}) {
      out += static_cast<char>(v & 0xFF);
      out += static_cast<char>(v >> 8);
    }
    out += bytes;
  }
};

Got unpack(const fs::path& file, const zip::Entry& e) {
  Got g;
  g.fault = zip::unpack(file, e, [&](std::span<const std::uint8_t> p) {
    g.bytes.append(p.begin(), p.end());
    return true;
  });
  return g;
}

Fault fault_of(const TempDir& dir, const std::string& bytes, const zip::Limits& limits = {}) {
  write_file(dir.path() / "a.zip", bytes);
  const zip::Listing l = zip::list(dir.path() / "a.zip", limits);
  CHECK((l.fault == Fault::None || l.entries.empty()));
  return l.fault;
}

}  // namespace

TEST_CASE("inflating: every kind of block, however the bytes come in") {
  for (const std::size_t piece : {std::size_t{1}, std::size_t{7}, std::size_t{70000}}) {
    CHECK(inflate(from_hex(kLines), 1u << 20, piece).bytes == lines());
    CHECK(inflate(from_hex(kFixed), 1u << 20, piece).bytes == "well, well, well, well");
  }
  Bits none;
  none.stored("", true);
  CHECK(inflate(none.out).fault == Fault::None);

  // A repeat from as far back as one can be, over the end of what is kept: 258 bytes from 32,768 before.
  std::string far;
  for (std::uint32_t i = 0; i < 32768; ++i) far += static_cast<char>((i * i * 7 + i / 3) >> 3);
  Bits b;
  b.stored(far, false);
  b.held = 0;
  b.put(1, 1);
  b.put(1, 2);
  b.word(0b11000101, 8);
  b.word(29, 5);
  b.put(8191, 13);
  b.word(0, 7);
  const Got g = inflate(b.out, 1u << 20, 4096);
  CHECK(g.fault == Fault::None);
  CHECK((g.bytes == far + far.substr(0, 258)));
}

TEST_CASE("inflating: what is broken is refused, and nothing is taken past its bound") {
  const std::string good = from_hex(kLines);
  for (std::size_t n = 0; n < good.size(); ++n) CHECK(inflate(good.substr(0, n)).fault == Fault::Damaged);
  CHECK(inflate(good, lines().size()).fault == Fault::None);
  CHECK(inflate(good, lines().size() - 1).fault == Fault::TooMuch);
  // A flipped bit gives another text or a refusal, and always an end.
  for (std::size_t i = 0; i < good.size() * 8; ++i) {
    std::string bad = good;
    bad[i / 8] = static_cast<char>(bad[i / 8] ^ (1 << (i % 8)));
    const Got g = inflate(bad, 1u << 16, 4096);
    CHECK((g.fault != Fault::None || g.bytes != lines() || i / 8 + 1 == good.size()));
  }
  Bits back;  // a repeat before the first byte
  back.put(1, 1);
  back.put(1, 2);
  back.word(1, 7);
  back.word(0, 5);
  back.word(0, 7);
  CHECK(inflate(back.out).fault == Fault::Damaged);
  CHECK(inflate("\x07").fault == Fault::Damaged);                             // a kind of block that isn't one
  CHECK(inflate(std::string("\x01\x01\x00\x00\x00", 5) + "a").fault == Fault::Damaged);  // a length that isn't sure
  std::size_t taken = 0;
  const std::string packed = good;
  bool given = false;
  CHECK(zip::inflate(
            [&](std::span<std::uint8_t> to) {
              if (given) return std::size_t{0};
              given = true;
              std::copy(packed.begin(), packed.end(), to.begin());
              return packed.size();
            },
            [&](std::span<const std::uint8_t> p) {
              taken += p.size();
              return false;
            },
            1u << 20) == Fault::Refused);
  CHECK(taken != 0);
}

TEST_CASE("a zip file's list and its files") {
  const TempDir dir;
  const fs::path file = dir.path() / "a.zip";
  write_file(file, zip_of({{"EldenNet/", ""},
                           {"EldenNet/plain.txt", "as it is"},
                           {.name = "EldenNet/sub/lines.txt", .bytes = lines(), .packed = from_hex(kLines)},
                           {"EldenNet/empty", ""}},
                          "a comment"));
  const zip::Listing l = zip::list(file);
  CHECK(l.fault == Fault::None);
  REQUIRE(l.entries.size() == 4);
  CHECK(l.entries[0].folder);
  CHECK_FALSE(l.entries[1].deflated);
  CHECK(l.entries[2].deflated);
  CHECK(l.entries[2].size == lines().size());
  CHECK(unpack(file, l.entries[1]).bytes == "as it is");
  CHECK(unpack(file, l.entries[2]).bytes == lines());
  CHECK(unpack(file, l.entries[3]).fault == Fault::None);
  // Whoever takes the bytes can say no.
  CHECK(zip::unpack(file, l.entries[2], [](std::span<const std::uint8_t>) { return false; }) == Fault::Refused);
  CHECK(zip::unpack(file, l.entries[1], [](std::span<const std::uint8_t>) { return false; }) == Fault::Refused);
  // A sum that is wrong, and a header that names another file.
  zip::Entry e = l.entries[1];
  e.crc ^= 1;
  CHECK(unpack(file, e).fault == Fault::Damaged);
  e = l.entries[1];
  e.at = l.entries[2].at;
  CHECK(unpack(file, e).fault == Fault::Damaged);
}

TEST_CASE("a zip file that isn't one, or not one for here") {
  const TempDir dir;
  CHECK(zip::list(dir.path() / "none.zip").fault == Fault::Unreadable);
  CHECK(fault_of(dir, "") == Fault::NotZip);
  CHECK(fault_of(dir, std::string(5000, 'x')) == Fault::NotZip);
  const std::string good = zip_of({{"a/b.txt", "text"}, {"a/c.txt", "more"}});
  CHECK(fault_of(dir, good) == Fault::None);
  CHECK(fault_of(dir, good.substr(0, good.size() - 1)) == Fault::NotZip);
  CHECK(fault_of(dir, good.substr(3)) == Fault::Damaged);
  CHECK(fault_of(dir, good, {.files = 1}) == Fault::TooMuch);
  CHECK(fault_of(dir, good, {.bytes = 7}) == Fault::TooMuch);
  CHECK(fault_of(dir, zip_of({{.name = "a", .bytes = "text", .flags = 1}})) == Fault::Other);       // a password
  CHECK(fault_of(dir, zip_of({{.name = "a", .bytes = "text", .method = 12}})) == Fault::Other);     // another packing
  CHECK(fault_of(dir, zip_of({{.name = "a", .bytes = "text", .unix_mode = 0xA1FF}})) == Fault::Other);  // a link
  CHECK(fault_of(dir, zip_of({{.name = "a", .bytes = "text", .unix_mode = 0x81A4}})) == Fault::None);
  // Two names over one file's bytes, the way a small file unpacks into a huge one.
  std::string twice = zip_of({{"a", std::string(4000, 'x')}, {"b", std::string(4000, 'x')}});
  twice.erase(4031, 4031);  // the second file's own bytes; its place in the list is then the first one's
  CHECK(fault_of(dir, twice) != Fault::None);
}

TEST_CASE("a zip file's names stay below its folder, and Windows can have them") {
  const TempDir dir;
  for (const char* name : {"EldenNet/eldennet.dll", "a", "a b/c-d_e.f (1)", "company.txt", "com/x", ".x"}) {
    CAPTURE(name);
    CHECK(zip::plain_name(name));
  }
  for (const char* name : {"", "/a", "a/", "a//b", "../a", "a/../b", "a/..", ".", "a/.", "a.", "a /b", "x:y", "a\\b", "nul",
                           "nul .txt", "a/CON.txt", "Com1", "lpt9.log", "a?b", "a\x01", "a\xC3\xA9", "a|b"}) {
    CAPTURE(name);
    CHECK_FALSE(zip::plain_name(name));
    CHECK(fault_of(dir, zip_of({{name, "text"}})) == (std::string_view(name) == "a/" ? Fault::Damaged : Fault::Names));
  }
  CHECK_FALSE(zip::plain_name(std::string(201, 'a')));
  CHECK(fault_of(dir, zip_of({{"a/B.txt", "1"}, {"A/b.TXT", "2"}})) == Fault::Names);  // one file to Windows
  CHECK(fault_of(dir, zip_of({{"a", "1"}, {"a/b", "2"}})) == Fault::Names);            // a file and a folder at once
  CHECK(fault_of(dir, zip_of({{"a/", ""}, {"a/b", "2"}})) == Fault::None);
}

TEST_CASE("a zip file with any byte changed never unpacks into something else unnoticed") {
  const TempDir dir;
  const fs::path file = dir.path() / "b.zip";
  const std::string good = zip_of({{.name = "a/lines", .bytes = lines(), .packed = from_hex(kLines)}, {"a/b", "text"}});
  std::size_t refused = 0;
  for (std::size_t i = 0; i < good.size(); ++i) {
    std::string bad = good;
    bad[i] = static_cast<char>(bad[i] ^ 0x15);
    write_file(file, bad);
    const zip::Listing l = zip::list(file);
    bool all = l.fault == Fault::None;
    for (const zip::Entry& e : l.entries) {
      const Got g = unpack(file, e);
      all = all && g.fault == Fault::None;
      if (g.fault == Fault::None) CHECK((g.bytes == lines() || g.bytes == "text"));
    }
    refused += all ? 0 : 1;
  }
  CHECK(refused > good.size() * 8 / 10);  // the rest are bytes that nobody reads: dates and the like
}
