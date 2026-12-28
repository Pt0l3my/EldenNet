#include "merges.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace en::recall {
namespace {

constexpr std::string_view kSpace = "\xE2\x96\x81";
// More of a text isn't looked at than so many letters for each piece it may have.
constexpr std::size_t kLettersAPiece = 8;

// How many bytes the letter at `i` has; 0 for a byte that is no UTF-8.
std::size_t letter(std::string_view s, std::size_t i) {
  const auto at = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
  const unsigned char b = at(i);
  if (b < 0x80) return 1;
  const std::size_t n = b >= 0xF0 && b < 0xF5 ? 4 : b >= 0xE0 && b < 0xF0 ? 3 : b >= 0xC2 && b < 0xE0 ? 2 : 0;
  if (n == 0 || i + n > s.size()) return 0;
  for (std::size_t k = 1; k < n; ++k) {
    if ((at(i + k) & 0xC0) != 0x80) return 0;
  }
  if ((b == 0xE0 && at(i + 1) < 0xA0) || (b == 0xED && at(i + 1) >= 0xA0)) return 0;
  if ((b == 0xF0 && at(i + 1) < 0x90) || (b == 0xF4 && at(i + 1) >= 0x90)) return 0;
  return n;
}

}  // namespace

bool Merges::read(const Gguf& file) {
  if (file.text("tokenizer.ggml.model") != "llama") return false;
  if (file.whole("tokenizer.ggml.add_space_prefix").value_or(1) == 0) return false;
  const std::vector<std::string_view> pieces = file.texts("tokenizer.ggml.tokens");
  const std::vector<std::int32_t> kinds = file.wholes("tokenizer.ggml.token_type");
  score_ = file.numbers("tokenizer.ggml.scores");
  if (pieces.empty() || pieces.size() > (1u << 20) || kinds.size() != pieces.size() || score_.size() != pieces.size()) {
    return false;
  }
  constexpr std::int32_t kNormal = 1, kByte = 6;
  byte_.assign(256, -1);
  at_.reserve(pieces.size() + 1);
  std::size_t all = 0;
  for (const std::string_view p : pieces) all += p.size();
  if (all > (1u << 28)) return false;
  text_.reserve(all);
  for (std::uint32_t n = 0; n < pieces.size(); ++n) {
    const std::string_view p = pieces[n];
    at_.push_back(static_cast<std::uint32_t>(text_.size()));
    text_ += p;
    if (kinds[n] == kNormal && !p.empty()) order_.push_back(n);
    if (kinds[n] == kByte && p.size() == 6 && p.substr(0, 3) == "<0x") {
      const auto digit = [](char c) {
        return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
      };
      const int high = digit(p[3]), low = digit(p[4]);
      if (high < 0 || low < 0) continue;
      byte_[static_cast<std::size_t>(high) * 16 + static_cast<std::size_t>(low)] = static_cast<std::int32_t>(n);
    }
  }
  at_.push_back(static_cast<std::uint32_t>(text_.size()));
  std::sort(order_.begin(), order_.end(), [&](std::uint32_t a, std::uint32_t b) {
    const std::string_view x = piece(a), y = piece(b);
    return x != y ? x < y : a < b;
  });
  const auto one = [&](std::string_view key) {
    const auto n = file.whole(key);
    return n && *n < pieces.size() ? static_cast<std::int32_t>(*n) : -1;
  };
  if (file.whole("tokenizer.ggml.add_bos_token").value_or(0) != 0) open_ = one("tokenizer.ggml.bos_token_id");
  if (file.whole("tokenizer.ggml.add_eos_token").value_or(0) != 0) close_ = one("tokenizer.ggml.eos_token_id");
  unknown_ = one("tokenizer.ggml.unknown_token_id");
  return open_ >= 0 && close_ >= 0;
}

std::int32_t Merges::find(std::string_view p) const {
  const auto it = std::lower_bound(order_.begin(), order_.end(), p,
                                   [&](std::uint32_t n, std::string_view want) { return piece(n) < want; });
  return it != order_.end() && piece(*it) == p ? static_cast<std::int32_t>(*it) : -1;
}

std::vector<std::int32_t> Merges::cut(std::string_view text, std::size_t most) const {
  // The text as the list has it: one sign before each word.
  std::string s;
  struct Part {
    std::size_t at, size;
    float with_next;  // how high the piece of this one and the next stands
  };
  std::vector<Part> parts;
  bool gap = true;
  for (std::size_t i = 0; i < text.size() && parts.size() < most * kLettersAPiece;) {
    const std::size_t n = letter(text, i);
    if (n == 0) {
      ++i;
      continue;
    }
    const auto b = static_cast<unsigned char>(text[i]);
    if (n == 1 && (b <= 0x20 || b == 0x7F)) {
      gap = true;
    } else {
      if (gap) {
        parts.push_back({s.size(), kSpace.size(), 0});
        s += kSpace;
        gap = false;
      }
      parts.push_back({s.size(), n, 0});
      s += text.substr(i, n);
    }
    i += n;
  }
  constexpr float kNone = -std::numeric_limits<float>::infinity();
  const auto rank = [&](std::size_t k) {
    if (k + 1 >= parts.size()) return kNone;
    const std::int32_t n = find(std::string_view(s).substr(parts[k].at, parts[k].size + parts[k + 1].size));
    return n >= 0 ? score_[static_cast<std::size_t>(n)] : kNone;
  };
  for (std::size_t k = 0; k < parts.size(); ++k) parts[k].with_next = rank(k);
  for (;;) {
    std::size_t best = parts.size();
    float high = kNone;
    for (std::size_t k = 0; k < parts.size(); ++k) {
      if (parts[k].with_next > high) high = parts[k].with_next, best = k;
    }
    if (best == parts.size()) break;
    parts[best].size += parts[best + 1].size;
    parts.erase(parts.begin() + static_cast<std::ptrdiff_t>(best) + 1);
    parts[best].with_next = rank(best);
    if (best > 0) parts[best - 1].with_next = rank(best - 1);
  }
  std::vector<std::int32_t> out{open_};
  for (const Part& p : parts) {
    const std::string_view had = std::string_view(s).substr(p.at, p.size);
    if (const std::int32_t n = find(had); n >= 0) {
      out.push_back(n);
      continue;
    }
    for (const char c : had) {
      const std::int32_t n = byte_[static_cast<unsigned char>(c)];
      if (n >= 0) {
        out.push_back(n);
      } else if (unknown_ >= 0) {
        out.push_back(unknown_);
        break;
      }
    }
  }
  if (out.size() > most - 1) out.resize(most - 1);
  out.push_back(close_);
  return out;
}

}  // namespace en::recall
