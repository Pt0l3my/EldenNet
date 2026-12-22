#include <doctest.h>

#include <optional>

#include "en/dk/dcx.hpp"
#include "en/dk/oodle.hpp"
#include "invented.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace en::dk;
using invented::Bytes;

namespace {

template <class T>
std::optional<FaultKind> kind(const en::proto::Expected<T, Fault>& e) {
  return e ? std::nullopt : std::optional(e.error().kind);
}

Bytes flat(invented::Rng& rng, std::size_t runs) {
  Bytes out;
  for (std::size_t i = 0; i < runs; ++i) out.insert(out.end(), 1 + rng() % 400, static_cast<std::byte>(rng() & 0xff));
  return out;
}

}  // namespace

TEST_CASE("dcx: a packed file unpacks to its size, and what follows it is left alone") {
  invented::Rng rng(100);
  invented::StandInKraken unpacker;
  const Bytes clear = flat(rng, 30);
  Bytes file = invented::dcx("KRAK", invented::squeeze(clear), static_cast<std::uint32_t>(clear.size()));
  const std::size_t own = file.size();
  file.resize(own + 13);
  CHECK(looks_packed(file));
  const auto h = read_dcx_header(file);
  REQUIRE(h);
  CHECK(h->packing == Packing::Kraken);
  CHECK(h->unpacked == clear.size());
  CHECK(h->file_bytes() == own);
  const auto out = unpack(file, unpacker);
  REQUIRE(out);
  CHECK(*out == clear);

  const auto empty = unpack(invented::dcx("KRAK", {}, 0), unpacker);
  REQUIRE(empty);
  CHECK(empty->empty());
}

TEST_CASE("dcx: what it refuses") {
  invented::Rng rng(101);
  invented::StandInKraken unpacker;
  const Bytes clear = flat(rng, 5);
  const Bytes packed = invented::squeeze(clear);
  const auto size = static_cast<std::uint32_t>(clear.size());
  const Bytes file = invented::dcx("KRAK", packed, size);
  for (std::size_t n = 0; n < file.size(); ++n) {
    CHECK(kind(unpack(std::span(file).first(n), unpacker)) == FaultKind::Malformed);
  }
  CHECK(unpacker.calls == 0);
  CHECK(kind(unpack(invented::dcx("KRAK", packed, size + 1), unpacker)) == FaultKind::Malformed);
  CHECK(kind(unpack(invented::dcx("KRAK", packed, size - 1), unpacker)) == FaultKind::Malformed);
  CHECK(kind(unpack(invented::dcx("DFLT", packed, size), unpacker)) == FaultKind::Unsupported);
  CHECK(kind(unpack(invented::dcx("ZSTD", packed, size), unpacker)) == FaultKind::Unsupported);
  CHECK(kind(unpack(invented::dcx("EDGE", packed, size), unpacker)) == FaultKind::Unsupported);
  CHECK(kind(unpack(file, unpacker, {.index = {}, .max_unpacked = size - 1})) == FaultKind::TooLarge);
  CHECK(read_dcx_header(invented::dcx("DFLT", packed, size))->packing == Packing::Deflate);
  CHECK(read_dcx_header(invented::dcx("ZSTD", packed, size))->packing == Packing::Zstd);
  CHECK(read_dcx_header(invented::dcx("EDGE", packed, size))->packing == Packing::Other);
  // Every byte of the header that the form fixes.
  for (const std::size_t at : {0x00u, 0x03u, 0x0bu, 0x0fu, 0x18u, 0x24u, 0x2fu, 0x44u, 0x4bu}) {
    Bytes bad = file;
    bad[at] ^= std::byte{1};
    CHECK(kind(read_dcx_header(bad)) == FaultKind::Malformed);
  }
  Bytes version = file;
  version[0x05] = std::byte{2};
  CHECK(kind(read_dcx_header(version)) == FaultKind::Unsupported);
  CHECK(FaultKind::Malformed == kind(read_dcx_header({})));
}

#ifdef _WIN32

namespace {

std::filesystem::path beside() {
  wchar_t path[1024];
  const DWORD n = GetModuleFileNameW(nullptr, path, 1024);
  REQUIRE(n > 0);
  REQUIRE(n < 1024);
  return std::filesystem::path(path).parent_path();
}

}  // namespace

TEST_CASE("oodle: a library in the game's folder is loaded and called") {
  // "standin" holds a newer library without the call, which is passed over, and one of ours with it.
  auto unpacker = load_oodle(beside() / "standin");
  if (!unpacker) FAIL(describe(unpacker.error()));
  CHECK((*unpacker)->takes(Packing::Kraken));
  CHECK_FALSE((*unpacker)->takes(Packing::Deflate));
  invented::Rng rng(102);
  for (int i = 0; i < 20; ++i) {
    const Bytes clear = flat(rng, 1 + rng() % 50);
    const auto size = static_cast<std::uint32_t>(clear.size());
    const Bytes packed = invented::squeeze(clear);
    const auto out = unpack(invented::dcx("KRAK", packed, size), **unpacker);
    REQUIRE(out);
    CHECK(*out == clear);
    CHECK(kind(unpack(invented::dcx("KRAK", packed, size + 1), **unpacker)) == FaultKind::Malformed);
  }
}

TEST_CASE("oodle: none, or one that is no library") {
  const auto none = load_oodle(beside() / "no-such-folder");
  REQUIRE_FALSE(none);
  CHECK(none.error() == Fault{FaultKind::NoOodle, 0, ERROR_FILE_NOT_FOUND, 0});
  const auto bare = load_oodle(beside() / "standin-bare");
  REQUIRE_FALSE(bare);
  CHECK(bare.error() == Fault{FaultKind::NoOodle, 0, ERROR_PROC_NOT_FOUND, 0});
}

#else

TEST_CASE("oodle: Windows only") { CHECK(kind(load_oodle(".")) == FaultKind::NoOodle); }

#endif
