// AES-128 decryption and SHA-256 against the standards' own examples, and AES against the tests' own encryption.
#include <doctest.h>

#include <string>
#include <string_view>

#include "en/dk/aes.hpp"
#include "en/dk/sha256.hpp"
#include "invented.hpp"

using en::dk::AesKey;
using en::dk::Sha256;
using invented::Bytes;

namespace {

Bytes hex(std::string_view text) {
  const auto digit = [](char c) { return static_cast<unsigned>(c <= '9' ? c - '0' : c - 'a' + 10); };
  Bytes out;
  for (std::size_t i = 0; i + 1 < text.size(); i += 2) {
    out.push_back(static_cast<std::byte>(digit(text[i]) * 16 + digit(text[i + 1])));
  }
  return out;
}

AesKey key_of(const Bytes& key) { return AesKey(std::span(key).first<16>()); }

std::span<const std::byte> bytes_of(std::string_view s) { return std::as_bytes(std::span(s.data(), s.size())); }

Bytes sum(std::string_view s) {
  Sha256 h;
  h.add(bytes_of(s));
  const Sha256::Digest d = h.finish();
  return Bytes(d.begin(), d.end());
}

}  // namespace

TEST_CASE("aes: FIPS 197 appendix C.1 and SP 800-38A F.1.2") {
  Bytes one = hex("69c4e0d86a7b0430d8cdb78070b4c55a");
  REQUIRE(key_of(hex("000102030405060708090a0b0c0d0e0f")).decrypt(one));
  CHECK(one == hex("00112233445566778899aabbccddeeff"));

  Bytes four = hex(
      "3ad77bb40d7a3660a89ecaf32466ef97f5d3d58503b9699de785895a96fdbaaf"
      "43b1cd7f598ece23881b00e3ed0306887b0c785e27e8ad3f8223207104725dd4");
  const Bytes clear = hex(
      "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
      "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710");
  const Bytes key = hex("2b7e151628aed2a6abf7158809cf4f3c");
  CHECK(invented::aes_encrypt(key, clear) == four);  // the tests' own encryption, on the same page
  REQUIRE(key_of(key).decrypt(four));
  CHECK(four == clear);
}

TEST_CASE("aes: what the tests encrypt comes back, and only whole blocks are taken") {
  invented::Rng rng(70);
  for (int i = 0; i < 200; ++i) {
    const Bytes key = invented::random_bytes(rng, 16);
    const Bytes clear = invented::random_bytes(rng, 16 * (rng() % 5));
    Bytes closed = invented::aes_encrypt(key, clear);
    AesKey k = key_of(key);
    AesKey moved(std::move(k));
    REQUIRE(moved.decrypt(closed));
    CHECK(closed == clear);
  }
  Bytes odd = invented::random_bytes(rng, 17);
  const Bytes before = odd;
  CHECK_FALSE(key_of(invented::random_bytes(rng, 16)).decrypt(odd));
  CHECK(odd == before);
}

TEST_CASE("sha-256: FIPS 180-4's examples, in one piece and in many") {
  CHECK(sum("") == hex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
  CHECK(sum("abc") == hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  CHECK(sum("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
        hex("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
  const std::string many(1'000'000, 'a');
  const Bytes expected = hex("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  CHECK(sum(many) == expected);
  for (const std::size_t piece : {1u, 63u, 64u, 65u, 1000u}) {
    Sha256 h;
    for (std::size_t at = 0; at < many.size(); at += piece) h.add(bytes_of(many).subspan(at, std::min(piece, many.size() - at)));
    const Sha256::Digest d = h.finish();
    CHECK(Bytes(d.begin(), d.end()) == expected);
  }
}
