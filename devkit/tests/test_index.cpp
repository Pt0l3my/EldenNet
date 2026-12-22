#include <doctest.h>

#include <algorithm>

#include "en/dk/index.hpp"
#include "invented.hpp"

using en::dk::ByteOrder;
using en::dk::FaultKind;
using en::dk::IndexFacts;
using en::dk::survey_index;
using invented::Bytes;

namespace {

const invented::Pair& pair(std::size_t i) {
  static const std::vector<invented::Pair> pairs = [] {
    invented::Rng rng(20);
    std::vector<invented::Pair> p;
    p.emplace_back(rng, 65537);
    p.emplace_back(rng, 65537);
    return p;
  }();
  return pairs[i];
}

void put32(Bytes& b, std::size_t at, std::uint32_t v) {
  for (std::size_t i = 0; i < 4; ++i) b[at + i] = static_cast<std::byte>(v >> (8 * i));
}

}  // namespace

TEST_CASE("index: the right key opens it whole, and the lead holds") {
  invented::Rng rng(21);
  for (const bool big : {false, true}) {
    CAPTURE(big);
    invented::IndexSpec spec = invented::spec(rng, 60);
    spec.big = big;
    const invented::WrittenIndex w = invented::write(spec);
    const Bytes stored = pair(0).close_all(w.plain);
    REQUIRE(stored.size() % 256 == 0);
    CHECK(en::dk::opens_start(pair(0).key(), stored));
    CHECK(en::dk::blocks_opened(pair(0).key(), stored) == stored.size() / 256);
    const auto plain = en::dk::open_index(pair(0).key(), stored);
    REQUIRE(plain);
    REQUIRE(plain->bytes().size() == stored.size() / 256 * 255);
    CHECK(std::equal(w.plain.begin(), w.plain.end(), plain->bytes().begin()));

    const IndexFacts f = survey_index(plain->bytes(), w.bdt_bytes);
    CHECK(f.holds());
    CHECK(f.order == (big ? ByteOrder::Big : ByteOrder::Little));
    CHECK(f.version == 1);
    CHECK(f.tail == plain->bytes().size() - w.plain.size());
    CHECK(f.salt_length == 8);
    CHECK(f.buckets == 7);
    CHECK(f.entry_bytes == 40);
    CHECK(f.entries == 60);
    CHECK(f.own_size == 60);
    CHECK(f.data_overlap == 0);
    CHECK(f.stored_bytes == w.bdt_bytes);
    CHECK(f.digest == en::dk::PartFacts{40, 40, 40, 0});
    CHECK(f.key == en::dk::PartFacts{45, 45, 90, 45});
  }
}

TEST_CASE("index: another key does not open it, nor one changed byte the right key") {
  invented::Rng rng(22);
  const invented::WrittenIndex w = invented::write(invented::spec(rng, 40));
  Bytes stored = pair(0).close_all(w.plain);
  CHECK_FALSE(en::dk::opens_start(pair(1).key(), stored));
  CHECK(en::dk::open_index(pair(1).key(), stored).error().kind == FaultKind::NoKey);
  // A changed byte in the sixth block: its number's first byte is no longer zero, but for chance.
  stored[5 * 256 + 200] ^= std::byte{1};
  CHECK(en::dk::opens_start(pair(0).key(), stored));
  const auto broken = en::dk::open_index(pair(0).key(), stored);
  REQUIRE_FALSE(broken);
  CHECK(broken.error().kind == FaultKind::NoKey);
  CHECK(broken.error().at == 5);
  CHECK(en::dk::blocks_opened(pair(0).key(), stored) == 5);
}

TEST_CASE("index: sizes that cannot be, and the caller's stop") {
  const en::dk::PublicKey key = pair(0).key();
  CHECK(en::dk::open_index(key, Bytes{}).error().kind == FaultKind::Malformed);
  CHECK(en::dk::open_index(key, Bytes(255)).error().kind == FaultKind::Malformed);
  CHECK(en::dk::open_index(key, Bytes(512), {.max_bytes = 511}).error().kind == FaultKind::TooLarge);
  CHECK_FALSE(en::dk::opens_start(key, Bytes(255)));
  const en::dk::StopToken stop([](const void*) noexcept { return true; }, nullptr);
  CHECK(en::dk::open_index(key, Bytes(256), {}, stop).error().kind == FaultKind::Stopped);
}

TEST_CASE("index: what each broken statement of the lead does to the facts") {
  invented::Rng rng(23);
  const invented::WrittenIndex w = invented::write(invented::spec(rng, 30, 3));
  REQUIRE(survey_index(w.plain, w.bdt_bytes).holds());
  Bytes b = w.plain;
  b[0] = std::byte{'X'};
  CHECK_FALSE(survey_index(b, w.bdt_bytes).magic);
  b = w.plain;
  b[4] = std::byte{7};
  CHECK(survey_index(b, w.bdt_bytes).order == ByteOrder::Other);
  b = w.plain;
  put32(b, 0x0c, static_cast<std::uint32_t>(b.size() + 1));  // a size past the end
  CHECK_FALSE(survey_index(b, w.bdt_bytes).size_holds);
  b = w.plain;
  put32(b, 0x18, static_cast<std::uint32_t>(b.size() - 0x1c));  // a salt up to the end, and one byte past it
  CHECK(survey_index(b, w.bdt_bytes).salt_in);
  put32(b, 0x18, static_cast<std::uint32_t>(b.size() - 0x1b));
  CHECK_FALSE(survey_index(b, w.bdt_bytes).salt_in);
  CHECK_FALSE(survey_index(b, w.bdt_bytes).holds());
  b = w.plain;
  b.push_back(std::byte{1});  // something after the size it gives
  CHECK_FALSE(survey_index(b, w.bdt_bytes).size_holds);
  b = w.plain;
  put32(b, 0x10, 0xffffffffu);  // buckets past the end
  CHECK(survey_index(b, w.bdt_bytes).entries == 0);
  CHECK_FALSE(survey_index(b, w.bdt_bytes).holds());
  b = w.plain;
  put32(b, 0x10, 0);
  CHECK_FALSE(survey_index(b, w.bdt_bytes).holds());
  b = w.plain;
  b[w.entries_at] ^= std::byte{1};  // a hash that belongs in another bucket
  CHECK(survey_index(b, w.bdt_bytes).in_bucket == 29);
  CHECK(survey_index(w.plain, w.bdt_bytes - 1).data_in == 29);  // a file past the .bdt's end
  const IndexFacts cut = survey_index(w.plain, w.bdt_bytes, {.max_entries = 10});
  CHECK(cut.entries == 10);
  CHECK(cut.cut);
  CHECK_FALSE(cut.holds());
}

TEST_CASE("index: entries of another length are seen by the buckets' distance") {
  // The same buckets over entries of 48 bytes: the survey reads them wrongly, and says why.
  Bytes b(0x1c + 3 * 8 + 48 * 9);
  for (std::size_t i = 0; i < 4; ++i) b[i] = static_cast<std::byte>("BHD5"[i]);
  b[4] = std::byte{0xff};
  put32(b, 0x0c, static_cast<std::uint32_t>(b.size()));
  put32(b, 0x10, 3);
  put32(b, 0x14, 0x1c);
  std::uint32_t at = 0x1c + 24;
  for (std::uint32_t i = 0; i < 3; ++i) {
    put32(b, 0x1c + 8 * i, i + 2);
    put32(b, 0x1c + 8 * i + 4, at);
    at += 48 * (i + 2);
  }
  CHECK(survey_index(b, 1000).entry_bytes == 48);
}

TEST_CASE("index: any bytes, cut anywhere, are surveyed without a fault") {
  invented::Rng rng(24);
  const invented::WrittenIndex w = invented::write(invented::spec(rng, 12, 3));
  for (std::size_t n = 0; n < w.plain.size(); ++n) {
    CHECK_FALSE(survey_index(std::span(w.plain).first(n), w.bdt_bytes).holds());
  }
  for (int i = 0; i < 20000; ++i) {
    Bytes b = w.plain;
    for (int k = 0; k < 3; ++k) b[rng() % b.size()] = static_cast<std::byte>(rng() & 0xff);
    (void)survey_index(b, rng() % 2 == 0 ? w.bdt_bytes : rng());
  }
}
