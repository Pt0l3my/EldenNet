#include "pieces.hpp"

#include "letters.hpp"

namespace en::recall {
namespace {

constexpr std::size_t kLettersMax = 100;  // a longer word is one unknown piece, as published

// The next letter of `s` from `i` on, which it moves; 0 for a byte that is no UTF-8.
char32_t next(std::string_view s, std::size_t& i) {
  const auto at = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
  const unsigned char b = at(i++);
  if (b < 0x80) return b;
  const int more = b >= 0xF0 && b < 0xF5 ? 3 : b >= 0xE0 ? 2 : b >= 0xC2 && b < 0xE0 ? 1 : 0;
  if (more == 0 || b >= 0xF5 || i + static_cast<std::size_t>(more) > s.size()) return 0;
  char32_t c = more == 3 ? b & 0x07 : more == 2 ? b & 0x0F : b & 0x1F;
  for (int k = 0; k < more; ++k) {
    const unsigned char m = at(i + static_cast<std::size_t>(k));
    if ((m & 0xC0) != 0x80) return 0;
    c = (c << 6) | (m & 0x3F);
  }
  i += static_cast<std::size_t>(more);
  return c;
}

void put(std::string& out, char32_t c) {
  if (c < 0x80) {
    out += static_cast<char>(c);
  } else if (c < 0x800) {
    out += static_cast<char>(0xC0 | (c >> 6));
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    out += static_cast<char>(0xE0 | (c >> 12));
    out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (c >> 18));
    out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  }
}

bool space(char32_t c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0xA0 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 ||
         c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

// What is no letter and no sign: it goes without a trace, as a mark that stands above the letter before it does.
bool nothing(char32_t c) {
  return c < 0x20 || (c >= 0x7F && c < 0xA0) || c == 0xAD || (c >= 0x300 && c < 0x370) ||
         (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || c == 0xFEFF ||
         c == 0xFFFD;
}

bool sign(char32_t c) {
  if (c < 0x80) return (c > 0x20 && c < '0') || (c > '9' && c < 'A') || (c > 'Z' && c < 'a') || (c > 'z' && c < 0x7F);
  return c == 0xA1 || c == 0xA7 || c == 0xAB || c == 0xB6 || c == 0xB7 || c == 0xBB || c == 0xBF ||
         (c >= 0x2010 && c <= 0x2027) || (c >= 0x2030 && c <= 0x205E && c != 0x2044 && c != 0x2052) ||
         (c >= 0x3001 && c <= 0x3003) || (c >= 0x3008 && c <= 0x3011);
}

// A letter that is a word of its own, as Chinese and Japanese ones are.
bool word_alone(char32_t c) {
  return (c >= 0x3400 && c <= 0x4DBF) || (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) ||
         (c >= 0x20000 && c <= 0x2FA1F);
}

char32_t plain(char32_t c) {
  if (c >= 'A' && c <= 'Z') return c + 0x20;
  if (c >= letters::kFirst && c < letters::kFirst + letters::kPlain.size()) return letters::kPlain[c - letters::kFirst];
  return c;
}

}  // namespace

bool Pieces::read(std::string_view list) {
  std::int32_t n = 0;
  bool has_open = false, has_close = false, has_unknown = false;
  for (std::size_t i = 0; i <= list.size(); ++n) {
    const std::size_t end = std::min(list.find('\n', i), list.size());
    const std::string_view p = list.substr(i, end - i);
    if (p == "[CLS]")
      open_ = n, has_open = true;
    else if (p == "[SEP]")
      close_ = n, has_close = true;
    else if (p == "[UNK]")
      unknown_ = n, has_unknown = true;
    if (p.size() > 2 && p.substr(0, 2) == "##")
      inside_.emplace(p.substr(2), n);
    else
      first_.emplace(p, n);
    i = end + 1;
  }
  return has_open && has_close && has_unknown;
}

void Pieces::word(std::string_view w, std::size_t letters, std::vector<std::int32_t>& out) const {
  if (w.empty()) return;
  const std::size_t before = out.size();
  std::size_t i = letters > kLettersMax ? w.size() + 1 : 0;
  while (i < w.size()) {
    const auto& list = i == 0 ? first_ : inside_;
    std::size_t len = w.size() - i;
    auto hit = list.end();
    for (; len > 0; --len) {
      if (i + len < w.size() && (static_cast<unsigned char>(w[i + len]) & 0xC0) == 0x80) continue;  // inside a letter
      hit = list.find(w.substr(i, len));
      if (hit != list.end()) break;
    }
    if (len == 0) break;
    out.push_back(hit->second);
    i += len;
  }
  if (i == w.size()) return;
  out.resize(before);  // a part of it is in no piece: the whole word is unknown
  out.push_back(unknown_);
}

std::vector<std::int32_t> Pieces::cut(std::string_view text, std::size_t most) const {
  std::vector<std::int32_t> out{open_};
  std::string w;
  std::size_t letters = 0;
  const auto end = [&] {
    word(w, letters, out);
    w.clear();
    letters = 0;
  };
  for (std::size_t i = 0; i < text.size() && out.size() < most;) {
    const char32_t c = next(text, i);
    if (space(c)) {
      end();
    } else if (nothing(c)) {
      continue;
    } else if (sign(c) || word_alone(c)) {
      end();
      put(w, c);
      letters = 1;
      end();
    } else {
      put(w, plain(c));
      ++letters;
    }
  }
  end();
  if (out.size() > most - 1) out.resize(most - 1);
  out.push_back(close_);
  return out;
}

}  // namespace en::recall
