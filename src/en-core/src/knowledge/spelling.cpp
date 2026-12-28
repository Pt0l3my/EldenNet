// Names as a hurried player types them (spelling.hpp).
#include "en/core/spelling.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <utility>

namespace en::core {

namespace {

constexpr std::size_t kLettersMin = 4;    // a shorter word is never read as a name, and no shorter name is looked for
constexpr std::size_t kLettersMax = 24;   // nor a longer one
constexpr std::size_t kTwoLetters = 8;    // both this long: two letters may be wrong
constexpr std::size_t kJoinedSound = 8;   // two words that together only sound like a name
constexpr std::size_t kJoinedPart = 3;
constexpr int kLetter = 10;               // a letter added, lost or changed
constexpr int kSlip = 9;                  // one vowel for another, or two neighbours swapped: what fingers do first
constexpr int kSound = 5;                 // the same by sound
constexpr int kNone = 1000;

// A word's Latin letters without their accents, of the two-byte ones a name here can hold; any other byte as it is.
std::string plain(std::string_view w) {
  std::string out;
  for (std::size_t i = 0; i < w.size(); ++i) {
    const auto a = static_cast<unsigned char>(w[i]);
    if (a == 0xC3 && i + 1 < w.size()) {
      const auto b = static_cast<unsigned char>(w[i + 1]);
      const char c = b >= 0xA0 && b <= 0xA5   ? 'a'
                     : b == 0xA7              ? 'c'
                     : b >= 0xA8 && b <= 0xAB ? 'e'
                     : b >= 0xAC && b <= 0xAF ? 'i'
                     : b == 0xB1              ? 'n'
                     : b >= 0xB2 && b <= 0xB6 ? 'o'
                     : b >= 0xB9 && b <= 0xBC ? 'u'
                                              : '\0';
      if (c != '\0') {
        out += c;
        ++i;
        continue;
      }
    }
    out += w[i];
  }
  return out;
}

// How a word sounds, roughly: ph as f, ck, qu, q and a c not before h as k, y as i, a letter doubled as one.
std::string sound(std::string_view w) {
  std::string out;
  const auto add = [&out](char c) {
    if (out.empty() || out.back() != c) out += c;
  };
  for (std::size_t i = 0; i < w.size(); ++i) {
    const char next = i + 1 < w.size() ? w[i + 1] : '\0';
    if (w[i] == 'p' && next == 'h') {
      add('f');
      ++i;
    } else if ((w[i] == 'c' && next == 'k') || (w[i] == 'q' && next == 'u')) {
      add('k');
      ++i;
    } else if (w[i] == 'q' || (w[i] == 'c' && next != 'h')) {
      add('k');
    } else {
      add(w[i] == 'y' ? 'i' : w[i]);
    }
  }
  return out;
}

// Which of the letters a to z a word holds, a bit each.
std::uint32_t letters(std::string_view w) {
  std::uint32_t out = 0;
  for (const char c : w) {
    if (c >= 'a' && c <= 'z') out |= std::uint32_t{1} << (c - 'a');
  }
  return out;
}

bool vowel(char c) { return std::string_view("aeiouy").find(c) != std::string_view::npos; }

// How far `a` is from `b`, in the weights above; kNone once it is past `cap`.
int apart(std::string_view a, std::string_view b, int cap) {
  using Row = std::array<int, kLettersMax + 1>;
  if (a.size() > kLettersMax || b.size() > kLettersMax) return kNone;
  Row before{}, last{}, now{};
  for (std::size_t j = 0; j <= b.size(); ++j) last[j] = kLetter * static_cast<int>(j);
  for (std::size_t i = 1; i <= a.size(); ++i) {
    now[0] = kLetter * static_cast<int>(i);
    int least = now[0];
    for (std::size_t j = 1; j <= b.size(); ++j) {
      const char x = a[i - 1], y = b[j - 1];
      const int change = x == y ? 0 : vowel(x) && vowel(y) ? kSlip : kLetter;
      now[j] = std::min({last[j] + kLetter, now[j - 1] + kLetter, last[j - 1] + change});
      if (i > 1 && j > 1 && x != y && x == b[j - 2] && a[i - 2] == y) now[j] = std::min(now[j], before[j - 2] + kSlip);
      least = std::min(least, now[j]);
    }
    if (least > cap + kLetter) return kNone;
    before = last;
    last = now;
  }
  return last[b.size()] > cap ? kNone : last[b.size()];
}

// The word without a plural's ending, where enough of it is left; the word itself first.
std::array<std::string_view, 3> endings(std::string_view w) {
  std::array<std::string_view, 3> out = {w, w, w};
  if (w.size() > 3 && w.back() == 's') out[1] = w.substr(0, w.size() - 1);
  if (w.size() > 4 && w.substr(w.size() - 2) == "es") out[2] = w.substr(0, w.size() - 2);
  return out;
}

bool same_letters(std::string_view a, std::string_view b) {
  std::string x(a), y(b);
  std::sort(x.begin(), x.end());
  std::sort(y.begin(), y.end());
  return x == y;
}

}  // namespace

std::string plain_letters(std::string_view word) { return plain(word); }

bool letters_off(std::string_view a, std::string_view b, int letters) {
  const std::size_t off = a.size() > b.size() ? a.size() - b.size() : b.size() - a.size();
  if (static_cast<int>(off) > letters) return false;
  // A letter changed is one gone and one come: more than two such apart for each, and there is nothing to work out.
  if (std::popcount(en::core::letters(a) ^ en::core::letters(b)) > 2 * letters) return false;
  return apart(a, b, letters * kLetter) < kNone;
}

void NameSpelling::add_name(std::string_view word) {
  if (word.empty()) return;
  Name n;
  n.word = std::string(word);
  n.plain = plain(word);
  n.sound = sound(n.plain);
  n.letters = letters(n.plain);
  names_.push_back(std::move(n));
}

void NameSpelling::add_known(std::string_view word) {
  if (!word.empty()) known_.emplace_back(word);
}

void NameSpelling::settle() {
  std::sort(names_.begin(), names_.end(), [](const Name& a, const Name& b) { return a.word < b.word; });
  names_.erase(std::unique(names_.begin(), names_.end(), [](const Name& a, const Name& b) { return a.word == b.word; }),
               names_.end());
  std::sort(known_.begin(), known_.end());
  known_.erase(std::unique(known_.begin(), known_.end()), known_.end());
}

bool NameSpelling::is_name(std::string_view word) const {
  const auto forms = endings(word);
  return std::any_of(forms.begin(), forms.end(), [&](std::string_view f) {
    const auto it = std::lower_bound(names_.begin(), names_.end(), f, [](const Name& n, std::string_view w) { return n.word < w; });
    return it != names_.end() && it->word == f;
  });
}

bool NameSpelling::is_known(std::string_view word) const {
  const auto forms = endings(word);
  return is_name(word) || std::any_of(forms.begin(), forms.end(), [&](std::string_view f) {
           return std::binary_search(known_.begin(), known_.end(), f);
         });
}

NameSpelling::Near NameSpelling::nearest(std::string_view word) const {
  Near best{kNone, nullptr};
  const std::string typed = plain(word);
  if (typed.size() < kLettersMin || typed.size() > kLettersMax) return best;
  const std::string heard = sound(typed);
  const std::uint32_t holds = letters(typed);
  for (const Name& n : names_) {
    const std::size_t size = n.plain.size();
    const std::size_t off = size > typed.size() ? size - typed.size() : typed.size() - size;
    if (size < kLettersMin || off > 2) continue;
    int cost = kSound;
    if (n.sound != heard) {
      const int cap = typed.size() >= kTwoLetters && size >= kTwoLetters ? 2 * kLetter : kLetter;
      if (kLetter * static_cast<int>(off) > cap) continue;
      if (size <= kLettersMin + 1 && typed.front() != n.plain.front()) continue;
      // A letter wrong is one letter gone and one come: more than two such apart for each is past the cap already.
      if (std::popcount(holds ^ n.letters) * kLetter > 2 * cap) continue;
      cost = apart(typed, n.plain, cap);
      if (cost > cap) continue;
      // Four letters are near too many words: only two of them swapped, or one more than there are.
      if (size == kLettersMin && typed.size() <= size && !same_letters(typed, n.plain)) continue;
    }
    if (cost < best.cost) {
      best = Near{cost, &n};
    } else if (cost == best.cost) {
      best.name = nullptr;
    }
  }
  return best;
}

const NameSpelling::Name* NameSpelling::joined(std::string_view a, std::string_view b) const {
  if (a.size() < kJoinedPart || b.size() < kJoinedPart || is_name(a) || is_name(b)) return nullptr;
  const std::string both = std::string(a) + std::string(b);
  const auto forms = endings(both);
  const std::string heard = both.size() >= kJoinedSound ? sound(plain(both)) : std::string();
  const Name* by_sound = nullptr;
  for (const Name& n : names_) {
    if (std::find(forms.begin(), forms.end(), std::string_view(n.word)) != forms.end()) return &n;
    if (!heard.empty() && n.sound == heard) by_sound = &n;
  }
  return by_sound;
}

NameSpelling::Line NameSpelling::read(std::vector<std::string> words, std::span<const std::string> leave) const {
  Line out{{}, {}};
  if (names_.empty()) return Line{std::move(words), {}};
  const auto left = [&](std::string_view w) {
    const auto forms = endings(w);
    return std::any_of(leave.begin(), leave.end(), [&](const std::string& l) {
      return std::find(forms.begin(), forms.end(), std::string_view(l)) != forms.end();
    });
  };
  std::size_t others = 0, unknown = 0;  // the words that are no name and were not read as one
  for (std::size_t i = 0; i < words.size(); ++i) {
    const std::string& w = words[i];
    const bool as_it_is = left(w);
    if (!as_it_is && i + 1 < words.size() && !left(words[i + 1])) {
      if (const Name* n = joined(w, words[i + 1])) {
        out.read.push_back({w + " " + words[i + 1], n->word});
        out.words.push_back(n->word);
        ++i;
        continue;
      }
    }
    if (as_it_is || is_known(w)) {
      others += is_name(w) ? 0 : 1;
      out.words.push_back(w);
      continue;
    }
    Near hit = nearest(w);
    if (w.size() > kLettersMin && w.back() == 's') {
      if (const Near one = nearest(std::string_view(w).substr(0, w.size() - 1)); one.cost < hit.cost) hit = one;
    }
    if (hit.name != nullptr) {
      out.read.push_back({w, hit.name->word});
      out.words.push_back(hit.name->word);
      continue;
    }
    ++others;
    ++unknown;
    out.words.push_back(w);
  }
  if (out.read.empty() || (others > 0 && unknown * 2 >= others)) return Line{std::move(words), {}};
  return out;
}

}  // namespace en::core
