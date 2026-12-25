#include "en/dk/keys.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "bignum.hpp"
#include "en/proto/base64.hpp"

namespace en::dk {
namespace {

using Bytes = std::span<const std::byte>;

constexpr std::size_t kPiece = 1u << 20;
// What may follow a place in a piece: a key of 4,096 bits with an exponent as long is under 1,100 bytes, 1,500 letters
// of base64 and their line ends, twice that in 16-bit letters.
constexpr std::size_t kBeyond = 8u << 10;
constexpr std::size_t kMaxLetters = 2048;
constexpr std::string_view kLabelEnd = "PUBLIC KEY-----";

unsigned at(Bytes b, std::size_t i) noexcept { return i < b.size() ? std::to_integer<unsigned>(b[i]) : 256u; }

// One DER element of the tag at the front of `b`: its content, and `b` moved past it. Lengths in DER's own form only.
std::optional<Bytes> element(Bytes& b, unsigned tag) noexcept {
  if (at(b, 0) != tag) return std::nullopt;
  const unsigned first = at(b, 1);
  std::size_t head = 2;
  std::size_t length = first;
  if (first == 0x81) {
    length = at(b, 2);
    head = 3;
    if (length < 0x80 || length > 0xff) return std::nullopt;
  } else if (first == 0x82) {
    if (at(b, 2) > 0xff || at(b, 3) > 0xff) return std::nullopt;
    length = at(b, 2) * 256u + at(b, 3);
    head = 4;
    if (length < 0x100) return std::nullopt;
  } else if (first >= 0x80) {
    return std::nullopt;
  }
  if (b.size() < head || b.size() - head < length) return std::nullopt;
  const Bytes content = b.subspan(head, length);
  b = b.subspan(head + length);
  return content;
}

// A DER whole number above zero, without the zero that keeps its sign.
std::optional<Bytes> positive(Bytes& b) noexcept {
  const std::optional<Bytes> content = element(b, 0x02);
  if (!content || content->empty() || at(*content, 0) >= 0x80) return std::nullopt;
  if (at(*content, 0) != 0) return content;
  if (content->size() < 2 || at(*content, 1) < 0x80) return std::nullopt;  // zero, or a zero it doesn't need
  return content->subspan(1);
}

struct Numbers {
  Bytes modulus;
  Bytes exponent;
};

// RSAPublicKey at the front of `b`: a sequence of two whole numbers that fill it.
std::optional<Numbers> rsa_public_key(Bytes b) noexcept {
  std::optional<Bytes> sequence = element(b, 0x30);
  if (!sequence) return std::nullopt;
  const std::optional<Bytes> modulus = positive(*sequence);
  if (!modulus) return std::nullopt;
  const std::optional<Bytes> exponent = positive(*sequence);
  if (!exponent || !sequence->empty() || modulus->size() < 64) return std::nullopt;
  return Numbers{*modulus, *exponent};
}

class Search {
 public:
  explicit Search(const KeyLimits& limits) noexcept : limits_(limits) {}

  // Every place of `piece` before `places` at which one of the forms may begin.
  void look(Bytes piece, std::size_t places) {
    for (std::size_t i = 0; i < places; ++i) {
      const unsigned c = std::to_integer<unsigned>(piece[i]);
      if (c == 0x30) {
        binary(piece.subspan(i), FoundBy::Binary);
      } else if (c == 'M') {
        text(piece.subspan(i), 1);
        text(piece.subspan(i), 2);
      } else if (c == 'P') {
        label(piece.subspan(i), 1);
        label(piece.subspan(i), 2);
      }
    }
  }

  FoundKeys take() noexcept { return std::move(found_); }

 private:
  // A letter of 8-bit (step 1) or 16-bit (step 2) text; 256 for anything else.
  static unsigned letter(Bytes b, std::size_t i, std::size_t step) noexcept {
    if (step == 2 && at(b, 2 * i + 1) != 0) return 256;
    return at(b, step * i);
  }

  void binary(Bytes b, FoundBy by) {
    const std::optional<Numbers> numbers = rsa_public_key(b);
    if (!numbers) return;
    auto key = PublicKey::make(numbers->modulus, numbers->exponent);
    if (!key) {
      ++found_.counts.refused;
      return;
    }
    ++(by == FoundBy::Text ? found_.counts.text_keys : found_.counts.binary_keys);
    const bool known = std::any_of(found_.keys.begin(), found_.keys.end(),
                                   [&](const FoundKey& k) { return k.key.same_as(*key); });
    if (known) return;
    if (found_.keys.size() >= limits_.max_keys) {
      found_.counts.full = true;
      return;
    }
    found_.keys.push_back(FoundKey{std::move(*key), by});
  }

  // Base64 that begins as a DER sequence of more than 127 bytes does: "MIG", "MIH" or "MII".
  void text(Bytes b, std::size_t step) {
    const unsigned third = letter(b, 2, step);
    if (letter(b, 0, step) != 'M' || letter(b, 1, step) != 'I' || third < 'G' || third > 'I') return;
    std::string letters;
    for (std::size_t i = 0; letters.size() < kMaxLetters; ++i) {
      const unsigned c = letter(b, i, step);
      if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
      const bool base64 = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' ||
                          c == '/' || c == '=';
      if (!base64) break;
      letters.push_back(static_cast<char>(c));
      if (c == '=' && letters.size() % 4 == 0) break;
    }
    letters.resize(letters.size() - letters.size() % 4);
    std::optional<std::string> bytes = proto::base64_decode(letters);
    big::wipe(letters.data(), letters.size());
    if (!bytes) return;
    ++found_.counts.texts;
    const Bytes der = std::as_bytes(std::span<const char>(*bytes));
    for (std::size_t i = 0; i < der.size(); ++i) {
      if (der[i] == std::byte{0x30}) binary(der.subspan(i), FoundBy::Text);
    }
    big::wipe(bytes->data(), bytes->size());
  }

  void label(Bytes b, std::size_t step) noexcept {
    for (std::size_t i = 0; i < kLabelEnd.size(); ++i) {
      if (letter(b, i, step) != static_cast<unsigned char>(kLabelEnd[i])) return;
    }
    ++found_.counts.labels;
  }

  KeyLimits limits_;
  FoundKeys found_;
};

}  // namespace

proto::Expected<FoundKeys, Fault> find_keys(const gal::ByteSource& file, const KeyLimits& limits, StopToken stop) {
  const std::uint64_t size = file.size();
  if (size > limits.max_file_bytes) {
    return proto::Unexpected{Fault{FaultKind::TooLarge, 0, size, limits.max_file_bytes}};
  }
  Search search(limits);
  std::vector<std::byte> buffer(static_cast<std::size_t>(std::min<std::uint64_t>(size, kPiece + kBeyond)));
  std::optional<Fault> fault;
  for (std::uint64_t begin = 0; begin < size; begin += kPiece) {
    if (stop.stop()) {
      fault = Fault{FaultKind::Stopped, begin, 0, 0};
      break;
    }
    const std::size_t length = static_cast<std::size_t>(std::min<std::uint64_t>(size - begin, buffer.size()));
    const std::span<std::byte> piece(buffer.data(), length);
    if (!file.read(begin, piece)) {
      fault = Fault{FaultKind::Io, begin, length, 0};
      break;
    }
    search.look(piece, std::min(length, kPiece));
  }
  big::wipe(buffer.data(), buffer.size());
  if (fault) return proto::Unexpected{*fault};
  return search.take();
}

}  // namespace en::dk
