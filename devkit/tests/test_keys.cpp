#include <doctest.h>

#include <algorithm>
#include <cstring>

#include "en/dk/index.hpp"
#include "en/dk/keys.hpp"
#include "invented.hpp"

using en::dk::FaultKind;
using en::dk::find_keys;
using en::dk::FoundBy;
using en::dk::FoundKeys;
using en::gal::SpanSource;
using invented::Bytes;

namespace {

Bytes text(std::string_view s) {
  const auto b = std::as_bytes(std::span<const char>(s));
  return Bytes(b.begin(), b.end());
}

void plant(Bytes& file, std::size_t at, const Bytes& what) {
  REQUIRE(at + what.size() <= file.size());
  std::copy(what.begin(), what.end(), file.begin() + static_cast<std::ptrdiff_t>(at));
}

FoundKeys find(const Bytes& file) {
  auto found = find_keys(SpanSource(file));
  REQUIRE(found);
  return std::move(*found);
}

const invented::Pair& pair(std::size_t i) {
  static const std::vector<invented::Pair> pairs = [] {
    invented::Rng rng(10);
    std::vector<invented::Pair> p;
    p.emplace_back(rng, 65537);
    p.emplace_back(rng, 3);
    return p;
  }();
  return pairs[i];
}

}  // namespace

TEST_CASE("keys: each usual form is found, and the key is the right one") {
  invented::Rng rng(11);
  struct Form {
    const char* name;
    Bytes bytes;
    FoundBy by;
    unsigned labels;
  };
  const std::string pem = pair(0).pem();
  std::string bare = pair(0).pem(4096, "");
  bare = bare.substr(30, bare.size() - 30 - 28);
  const Form forms[] = {
      {"PEM", text(pem), FoundBy::Text, 2},
      {"PEM with Windows line ends", text(pair(0).pem(76, "\r\n")), FoundBy::Text, 2},
      {"PEM on one line", text(pair(0).pem(4096, "")), FoundBy::Text, 2},
      {"PEM in 16-bit letters", invented::wide(pem), FoundBy::Text, 2},
      {"base64 without a label", text(bare), FoundBy::Text, 0},
      {"DER", pair(0).der(), FoundBy::Binary, 0},
      {"DER in a SubjectPublicKeyInfo", pair(0).spki(), FoundBy::Binary, 0},
  };
  for (const Form& form : forms) {
    CAPTURE(form.name);
    Bytes file(20000);
    plant(file, 7001, form.bytes);
    const FoundKeys found = find(file);
    REQUIRE(found.keys.size() == 1);
    CHECK(found.keys[0].by == form.by);
    CHECK(found.keys[0].key.same_as(pair(0).key()));
    CHECK(found.counts.labels == form.labels);
    CHECK(found.counts.text_keys == (form.by == FoundBy::Text ? 1 : 0));
    CHECK(found.counts.binary_keys == (form.by == FoundBy::Binary ? 1 : 0));
    CHECK(found.counts.refused == 0);
  }
}

TEST_CASE("keys: any exponent a key carries is taken") {
  invented::Rng rng(12);
  Bytes n = invented::random_bytes(rng, 256);
  n.front() |= std::byte{0x80};
  n.back() |= std::byte{1};
  for (const std::size_t size : {std::size_t{1}, std::size_t{4}, std::size_t{8}, std::size_t{9}, std::size_t{200}}) {
    CAPTURE(size);
    Bytes e = invented::random_bytes(rng, size);
    e.front() |= std::byte{0x40};
    e.back() |= std::byte{1};
    const FoundKeys found = find(invented::der_of(n, e));
    REQUIRE(found.keys.size() == 1);
    const auto key = en::dk::PublicKey::make(n, e);
    REQUIRE(key);
    CHECK(found.keys[0].key.same_as(*key));
  }
}

TEST_CASE("keys: a key across the edge between two pieces, and at the end of the file") {
  const Bytes der = pair(0).der();
  const Bytes pem = invented::wide(pair(1).pem());
  Bytes file((1u << 20) + 5000);
  plant(file, (1u << 20) - 100, der);
  plant(file, file.size() - pem.size(), pem);
  const FoundKeys found = find(file);
  REQUIRE(found.keys.size() == 2);
  CHECK(found.keys[0].key.same_as(pair(0).key()));
  CHECK(found.keys[1].key.same_as(pair(1).key()));
  CHECK(found.counts.binary_keys == 1);
  CHECK(found.counts.text_keys == 1);
}

TEST_CASE("keys: a key written twice is kept once, and a limit is a limit") {
  Bytes file(4000);
  plant(file, 100, pair(0).der());
  plant(file, 1000, pair(0).spki());
  plant(file, 2000, pair(1).der());
  const FoundKeys found = find(file);
  CHECK(found.keys.size() == 2);
  CHECK(found.counts.binary_keys == 3);
  CHECK_FALSE(found.counts.full);
  const auto one = find_keys(SpanSource(file), {.max_keys = 1});
  REQUIRE(one);
  CHECK(one->keys.size() == 1);
  CHECK(one->counts.full);
  CHECK(find_keys(SpanSource(file), {.max_file_bytes = 3999}).error().kind == FaultKind::TooLarge);
}

TEST_CASE("keys: broken forms are not keys, and nothing is read past the end") {
  const Bytes der = pair(0).der();
  for (std::size_t n = 0; n < der.size(); ++n) CHECK(find(Bytes(der.begin(), der.begin() + static_cast<std::ptrdiff_t>(n))).keys.empty());
  // Every byte of the lengths and tags, changed in every way: none may be read past the end, whatever it finds.
  const std::size_t places[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9 + 256, 10 + 256};
  for (const std::size_t at : places) {
    for (unsigned v = 0; v < 256; ++v) {
      Bytes changed = der;
      changed[at] = static_cast<std::byte>(v);
      CHECK(find(changed).keys.size() <= 1);
    }
  }
  const std::string pem = pair(0).pem();
  CHECK(find(text(pem.substr(0, 200))).keys.empty());
  std::string stray = pem;
  stray[100] = '*';
  CHECK(find(text(stray)).keys.empty());
  CHECK(find({}).keys.empty());
}

TEST_CASE("keys: random bytes hold none, and the caller can stop") {
  invented::Rng rng(13);
  const Bytes file = invented::random_bytes(rng, 3u << 20);
  CHECK(find(file).keys.empty());
  int asked = 0;
  const en::dk::StopToken stop([](const void* c) noexcept { return ++*static_cast<int*>(const_cast<void*>(c)) > 2; }, &asked);
  const auto stopped = find_keys(SpanSource(file), {}, stop);
  REQUIRE_FALSE(stopped);
  CHECK(stopped.error().kind == FaultKind::Stopped);
  CHECK(stopped.error().at == 2u << 20);
}
