#include <doctest.h>

#include <optional>
#include <string>

#include "en/dk/bnd4.hpp"
#include "invented.hpp"

using namespace en::dk;
using invented::Bytes;

namespace {

template <class T>
std::optional<FaultKind> kind(const en::proto::Expected<T, Fault>& e) {
  return e ? std::nullopt : std::optional(e.error().kind);
}

invented::BinderSpec some(invented::Rng& rng, std::size_t count) {
  invented::BinderSpec s;
  for (std::size_t i = 0; i < count; ++i) {
    s.files.push_back({static_cast<std::int32_t>(100 * i) - 1, "\\invented\\part\\file" + std::to_string(i) + ".bin",
                       invented::random_bytes(rng, rng() % 200), i % 3 == 0});
  }
  return s;
}

void check(const invented::BinderSpec& s, const Bytes& bytes) {
  const auto b = open_binder(bytes);
  if (!b) FAIL(describe(b.error()));
  REQUIRE(b->files().size() == s.files.size());
  for (std::size_t i = 0; i < s.files.size(); ++i) {
    const Binder::File& f = b->files()[i];
    const invented::Inner& w = s.files[i];
    CHECK(Bytes(f.bytes.begin(), f.bytes.end()) == w.bytes);
    CHECK(f.packed == w.packed);
    CHECK(f.own_size == ((s.form & 0x20) != 0 ? w.bytes.size() : 0));
    CHECK(f.id == ((s.form & 0x02) != 0 || s.form == 0x04 ? w.id : -1));
    CHECK(b->name(f) == ((s.form & 0x0c) != 0 ? w.name : ""));
  }
}

}  // namespace

TEST_CASE("binder: every form, both byte orders, both ways of writing the bits") {
  invented::Rng rng(110);
  std::size_t forms = 0;
  for (unsigned form = 0; form < 0x80; form += 2) {
    for (int ways = 0; ways < 8; ++ways) {
      invented::BinderSpec s = some(rng, 1 + rng() % 4);
      s.form = form;
      s.big = (ways & 1) != 0;
      s.bits_turned = (ways & 2) != 0;
      s.wide = (ways & 4) != 0;
      check(s, invented::binder(s));
      ++forms;
    }
  }
  CHECK(forms == 512);
  invented::BinderSpec none;
  check(none, invented::binder(none));
}

TEST_CASE("binder: cut anywhere it is refused or gives what it still holds, and never more") {
  invented::Rng rng(111);
  const invented::BinderSpec s = some(rng, 5);
  const Bytes bytes = invented::binder(s);
  CHECK(looks_like_binder(bytes));
  for (std::size_t n = 0; n < bytes.size(); ++n) {
    CHECK(kind(open_binder(std::span(bytes).first(n))) == FaultKind::Malformed);
  }
}

TEST_CASE("binder: each field of the header and of a record, written wrong") {
  invented::Rng rng(112);
  const invented::BinderSpec s = some(rng, 3);
  const Bytes bytes = invented::binder(s);
  const auto with = [&](std::size_t at, std::uint64_t v, unsigned n, const Limits& limits = {}) {
    Bytes bad = bytes;
    for (unsigned i = 0; i < n; ++i) bad[at + i] = static_cast<std::byte>((v >> (8 * i)) & 0xff);
    return kind(open_binder(bad, limits));
  };
  CHECK(with(0, 'B', 1) == std::nullopt);
  CHECK(with(0, 'X', 1) == FaultKind::Malformed);
  CHECK(with(0x09, 2, 1) == FaultKind::Unsupported);
  CHECK(with(0x0a, 2, 1) == FaultKind::Unsupported);
  CHECK(with(0x30, 2, 1) == FaultKind::Unsupported);
  CHECK(with(0x0c, 0xffffffff, 4) == FaultKind::TooLarge);
  CHECK(with(0x0c, 49'999, 4) == FaultKind::Malformed);
  CHECK(with(0x0c, 3, 4, {.index = {}, .max_binder_files = 2}) == FaultKind::TooLarge);
  CHECK(with(0x10, 0x41, 8) == FaultKind::Unsupported);
  CHECK(with(0x20, 0x25, 8) == FaultKind::Unsupported);
  CHECK(with(0x31, 0x00, 1) == FaultKind::Unsupported);
  // The form 0x74: flags, -1, stored, own, place (8), name. The first record is at 0x40.
  CHECK(with(0x44, 0, 4) == FaultKind::Unsupported);
  CHECK(with(0x48, bytes.size() + 1, 8) == FaultKind::Malformed);
  CHECK(with(0x48, ~std::uint64_t{0}, 8) == FaultKind::Malformed);
  CHECK(with(0x58, bytes.size() + 1, 8) == FaultKind::Malformed);
  CHECK(with(0x58, ~std::uint64_t{0}, 8) == FaultKind::Malformed);
  CHECK(with(0x60, bytes.size(), 4) == FaultKind::Malformed);
  CHECK(with(0x60, 3, 4) == FaultKind::Malformed);
}

TEST_CASE("binder: names past ASCII, halves of a pair, and ones that never end") {
  invented::BinderSpec s;
  s.files.push_back({1, "abcdefgh", {}, false});
  Bytes bytes = invented::binder(s);
  const std::size_t name = 0x40 + 0x24;
  const auto write = [&](std::initializer_list<unsigned> letters) {
    std::size_t at = name;
    for (const unsigned c : letters) {
      bytes[at++] = static_cast<std::byte>(c & 0xff);
      bytes[at++] = static_cast<std::byte>(c >> 8);
    }
  };
  const auto read = [&](const Limits& limits = {}) {
    const auto b = open_binder(bytes, limits);
    REQUIRE(b);
    return b->name(b->files()[0]);
  };
  CHECK(read() == "abcdefgh");
  CHECK(read({.index = {}, .max_name = 3}) == "abc");
  write({0xe9, 0x30a2, 0xd83d, 0xde00, 0xdc00, 0xd800, 0x41, 0});
  CHECK(read() == "\xc3\xa9\xe3\x82\xa2\xf0\x9f\x98\x80\xef\xbf\xbd\xef\xbf\xbd" "A");
  bytes[0x58] = std::byte{0x40};  // the inner file is empty: its place moves, so that the binder may end in the name
  bytes[0x59] = std::byte{0};
  bytes.resize(name + 4);
  write({0x41, 0xd83d});
  CHECK(read() == "A\xef\xbf\xbd");
  bytes.resize(name + 3);
  CHECK(read() == "A");
}

TEST_CASE("binder: in two files, the records give places in the second") {
  invented::Rng rng(119);
  for (const unsigned form : {0x74u, 0x2eu, 0x54u}) {
    invented::BinderSpec s = some(rng, 9);
    s.form = form;
    const auto [first, second] = invented::split_binder(s);
    CHECK(looks_like_first(first));
    CHECK(looks_like_second(second));
    CHECK(kind(open_binder(first)) == FaultKind::Malformed);  // it is no whole binder
    CHECK(kind(open_split_binder(second, second.size())) == FaultKind::Malformed);
    const auto b = open_split_binder(first, second.size());
    REQUIRE(b);
    REQUIRE(b->files().size() == s.files.size());
    for (std::size_t i = 0; i < s.files.size(); ++i) {
      const Binder::File& f = b->files()[i];
      CHECK(f.bytes.empty());
      REQUIRE(f.at + f.stored <= second.size());
      const auto from = second.begin() + static_cast<std::ptrdiff_t>(f.at);
      CHECK(Bytes(from, from + static_cast<std::ptrdiff_t>(f.stored)) == s.files[i].bytes);
      CHECK(b->name(f) == s.files[i].name);
      CHECK(f.packed == s.files[i].packed);
    }
    s.files.back().bytes = invented::random_bytes(rng, 5);
    const auto shorter = invented::split_binder(s);
    CHECK(open_split_binder(shorter.first, shorter.second.size()));
    CHECK(kind(open_split_binder(shorter.first, shorter.second.size() - 1)) == FaultKind::Malformed);
  }
}
