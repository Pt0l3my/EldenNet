#include <doctest.h>

#include <type_traits>

#include "en/dk/index.hpp"
#include "invented.hpp"

using en::dk::Exponent;
using en::dk::FaultKind;
using en::dk::PublicKey;
using invented::Bytes;

// A key's numbers have no way out: it cannot be copied, and there is nothing to print it with.
static_assert(!std::is_copy_constructible_v<PublicKey> && !std::is_copy_assignable_v<PublicKey>);
static_assert(std::is_nothrow_move_constructible_v<PublicKey>);

TEST_CASE("rsa: a key opens what its pair closed, with each exponent") {
  invented::Rng rng(1);
  const std::pair<std::uint32_t, Exponent> kinds[] = {{3, Exponent::E3},     {5, Exponent::E5},       {17, Exponent::E17},
                                                      {257, Exponent::E257}, {65537, Exponent::E65537}, {65539, Exponent::Other}};
  for (const auto& [e, kind] : kinds) {
    CAPTURE(e);
    const invented::Pair pair(rng, e);
    const PublicKey key = pair.key();
    CHECK(key.block_bytes() == 256);
    CHECK(key.exponent() == kind);
    Bytes block = invented::random_bytes(rng, 256);
    block[0] = std::byte{0};
    Bytes out(256);
    REQUIRE(key.open(pair.close(block), out));
    CHECK(out == block);
  }
}

TEST_CASE("rsa: what a key refuses to open") {
  invented::Rng rng(2);
  const invented::Pair pair(rng, 65537);
  const PublicKey key = pair.key();
  Bytes out(256);
  CHECK_FALSE(key.open(pair.modulus(), out));                    // not below the modulus
  CHECK_FALSE(key.open(Bytes(256, std::byte{0xff}), out));
  CHECK_FALSE(key.open(Bytes(255), out));
  Bytes shorter(255);
  CHECK_FALSE(key.open(Bytes(256), shorter));
  Bytes zero(256);
  CHECK(key.open(zero, out));
  CHECK(out == zero);
}

TEST_CASE("rsa: the numbers a key is refused for") {
  invented::Rng rng(3);
  Bytes n = invented::random_bytes(rng, 256);
  n.front() |= std::byte{0x80};
  n.back() |= std::byte{1};
  CHECK(PublicKey::make(n, 3));
  CHECK(PublicKey::make(n, 1).error().kind == FaultKind::Malformed);
  CHECK(PublicKey::make(n, 0).error().kind == FaultKind::Malformed);
  CHECK(PublicKey::make(n, 4).error().kind == FaultKind::Malformed);
  CHECK(PublicKey::make(n, std::span<const std::byte>{}).error().kind == FaultKind::Malformed);
  CHECK(PublicKey::make(n, n).error().kind == FaultKind::Malformed);  // not below the modulus
  Bytes wide(257, std::byte{1});
  CHECK(PublicKey::make(n, wide).error().kind == FaultKind::Malformed);
  Bytes even = n;
  even.back() &= std::byte{0xfe};
  CHECK(PublicKey::make(even, 3).error().kind == FaultKind::Malformed);
  Bytes low = n;
  low.front() &= std::byte{0x7f};
  CHECK(PublicKey::make(low, 3).error().kind == FaultKind::Unsupported);
  for (const std::size_t size : {std::size_t{0}, std::size_t{64}, std::size_t{255}, std::size_t{257}, std::size_t{1024}}) {
    CHECK(PublicKey::make(Bytes(size, std::byte{0xff}), 3).error().kind == FaultKind::Unsupported);
  }
  for (const std::size_t size : {std::size_t{128}, std::size_t{384}, std::size_t{512}}) {
    const auto key = PublicKey::make(Bytes(size, std::byte{0xff}), 3);
    REQUIRE(key);
    CHECK(key->block_bytes() == size);
  }
}

TEST_CASE("rsa: a long exponent, and a key that moved away") {
  invented::Rng rng(4);
  Bytes n = invented::random_bytes(rng, 128);
  n.front() |= std::byte{0x80};
  n.back() |= std::byte{1};
  Bytes e(20);
  e[0] = std::byte{1};  // 2^152 + 1: 152 squarings and one product
  e[19] = std::byte{1};
  auto made = PublicKey::make(n, e);
  REQUIRE(made);
  PublicKey key = std::move(*made);
  Bytes in(128), out(128), step(128);
  in[127] = std::byte{2};
  REQUIRE(key.open(in, out));
  // The same by 152 squarings: x^(2^152) x = x^(2^152 + 1).
  const auto cube = PublicKey::make(n, 3);
  REQUIRE(cube);
  CHECK(key.exponent() == Exponent::Other);
  CHECK_FALSE(key.same_as(*cube));
  const PublicKey moved = std::move(key);
  CHECK(moved.open(in, step));
  CHECK(step == out);
  CHECK_FALSE(key.open(in, step));  // NOLINT(bugprone-use-after-move): it says so
  CHECK(key.block_bytes() == 0);
}
