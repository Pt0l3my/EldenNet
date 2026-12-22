#pragma once
// The quick searches for RSA public keys in an executable file (proposal 0013 §5): by the two forms in which such keys
// are usually written, both published, with nothing of the game in the description:
//
//   text     base64 of the binary form below, as in a PEM file (RFC 7468), with its label or without, in 8-bit or
//            16-bit letters, on one line or several
//   binary   RSAPublicKey in DER (RFC 8017 §A.1.1): a sequence of two whole numbers, the modulus and the exponent. The
//            same form lies inside a SubjectPublicKeyInfo and a certificate
//
// Any program holds such keys for its own purposes (its signature's certificates, for one), so what is found is a
// candidate, and only an index it opens whole makes it an archive's key (index.hpp).
#include <cstdint>
#include <span>
#include <vector>

#include "en/dk/fault.hpp"
#include "en/dk/rsa.hpp"
#include "en/dk/stop.hpp"
#include "en/gal/pe.hpp"
#include "en/proto/expected.hpp"

namespace en::dk {

enum class FoundBy : std::uint8_t { Text, Binary, Trial };

struct FoundKey {
  PublicKey key;
  FoundBy by = FoundBy::Binary;
};

struct KeyLimits {
  std::uint64_t max_file_bytes = 1ull << 30;
  std::uint32_t max_keys = 4096;  // different keys kept; a program's certificates may be many
};

// What the searches met, in numbers. A key met twice is counted each time and kept once.
struct KeyCounts {
  std::uint64_t labels = 0;       // texts that end a PEM label of a public key, whether or not a key follows
  std::uint64_t texts = 0;        // runs of base64 that begin as the binary form does
  std::uint64_t text_keys = 0;    // keys in them
  std::uint64_t binary_keys = 0;  // keys in the binary form
  std::uint64_t refused = 0;      // in either form, of a length or with numbers that PublicKey refuses
  bool full = false;              // max_keys reached: later keys were counted and not kept
};

struct FoundKeys {
  std::vector<FoundKey> keys;  // in the order they were met, the text form's and the binary form's together
  KeyCounts counts;
};

// Reads the file in pieces of 1 MiB. Faults: TooLarge, Io, Stopped.
[[nodiscard]] proto::Expected<FoundKeys, Fault> find_keys(const gal::ByteSource& file, const KeyLimits& limits = {},
                                                          StopToken stop = {});

}  // namespace en::dk
