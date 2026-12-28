// The library's search words as a hurried player types them (word_slips.hpp).
#include "en/core/word_slips.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "en/core/knowledge.hpp"    // topic_words
#include "en/core/speech_lint.hpp"  // lint_words

namespace en::core {

namespace {

constexpr std::size_t kLettersMin = 4;  // of a search word; under five, two swapped is all that is read

bool vowel(char c) { return std::string_view("aeiouy").find(c) != std::string_view::npos; }

// Whether two keys lie side by side in a row of an English keyboard.
bool beside(char a, char b) {
  static constexpr auto kRows = std::to_array<std::string_view>({"qwertyuiop", "asdfghjkl", "zxcvbnm"});
  return std::any_of(kRows.begin(), kRows.end(), [&](std::string_view row) {
    const std::size_t x = row.find(a), y = row.find(b);
    return x != std::string_view::npos && y != std::string_view::npos && (x + 1 == y || y + 1 == x);
  });
}

bool letters_only(std::string_view w) {
  return std::all_of(w.begin(), w.end(), [](char c) { return c >= 'a' && c <= 'z'; });
}

// Of two words one slip apart, whether it is two neighbours swapped.
bool swapped(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::is_permutation(a.begin(), a.end(), b.begin());
}

// Whether the second is the first with a plural's ending.
bool plural(std::string_view one, std::string_view more) {
  return more.size() == one.size() + 1 && more.back() == 's' && more.starts_with(one);
}

}  // namespace

bool one_slip(std::string_view typed, std::string_view word) {
  if (typed.size() < 2 || word.size() < 2 || typed.front() != word.front()) return false;
  std::size_t at = 0;  // the first letter that differs
  while (at < typed.size() && at < word.size() && typed[at] == word[at]) ++at;
  if (typed.size() == word.size()) {
    if (at == word.size()) return false;  // the word itself
    if (typed.substr(at + 1) == word.substr(at + 1)) {
      return (vowel(typed[at]) && vowel(word[at])) || beside(typed[at], word[at]);
    }
    return at + 1 < word.size() && typed[at] == word[at + 1] && typed[at + 1] == word[at] &&
           typed.substr(at + 2) == word.substr(at + 2);
  }
  if (typed.size() + 1 == word.size()) return at < typed.size() && typed.substr(at) == word.substr(at + 1);  // lost
  if (typed.size() != word.size() + 1 || typed.substr(at + 1) != word.substr(at)) return false;
  // One too many, the same as a neighbour of its or hit along with one.
  const auto by = [&](std::size_t k) {
    return k < typed.size() && (typed[k] == typed[at] || beside(typed[k], typed[at]));
  };
  return by(at - 1) || by(at + 1);
}

void WordSlips::add_word(std::string_view word) {
  if (word.size() >= kLettersMin && letters_only(word)) words_.emplace_back(word);
}

void WordSlips::add_as_typed(std::string_view word) { as_typed_.emplace_back(word); }

void WordSlips::settle() {
  for (std::vector<std::string>* of : {&words_, &as_typed_}) {
    std::sort(of->begin(), of->end());
    of->erase(std::unique(of->begin(), of->end()), of->end());
  }
}

std::string_view WordSlips::meant(std::string_view typed) const {
  if (typed.size() < kLettersMin || !letters_only(typed)) return {};
  const std::string_view one = typed.back() == 's' ? typed.substr(0, typed.size() - 1) : std::string_view();
  for (const std::vector<std::string>* of : {&words_, &as_typed_}) {
    for (const std::string_view as : {typed, one}) {
      if (!as.empty() && std::binary_search(of->begin(), of->end(), as)) return {};
    }
  }
  const auto first = [](std::string_view w) { return w.front(); };
  const auto from = std::lower_bound(words_.begin(), words_.end(), typed.substr(0, 1));
  // The word as it was typed, and then without a plural's ending: "mercants" where only merchant is a search word.
  for (const std::string_view as : {typed, one}) {
    if (as.size() < kLettersMin) continue;
    std::string_view found;
    bool two = false;
    for (auto it = from; it != words_.end() && first(*it) == typed.front(); ++it) {
      if (!one_slip(as, *it) || (it->size() == kLettersMin && !swapped(as, *it))) continue;
      two = two || (!found.empty() && !plural(found, *it));
      found = *it;
    }
    if (two) return {};
    if (!found.empty()) return found;
  }
  return {};
}

std::vector<std::string> written_out(std::string_view line) {
  using Short = std::pair<std::string_view, std::array<std::string_view, 2>>;
  // None that could be somebody's name ("wat"): this is done before any name is read.
  static constexpr auto kShort = std::to_array<Short>({
      {"who's", {"who", "is"}},      {"what's", {"what", "is"}},    {"where's", {"where", "is"}},
      {"how's", {"how", "is"}},      {"when's", {"when", "is"}},    {"there's", {"there", "is"}},
      {"that's", {"that", "is"}},    {"i'm", {"i", "am"}},          {"you're", {"you", "are"}},
      {"they're", {"they", "are"}},  {"whos", {"who", "is"}},       {"whats", {"what", "is"}},
      {"wheres", {"where", "is"}},   {"hows", {"how", "is"}},       {"whens", {"when", "is"}},
      {"theres", {"there", "is"}},   {"thats", {"that", "is"}},     {"im", {"i", "am"}},
      {"youre", {"you", "are"}},     {"theyre", {"they", "are"}},   {"wanna", {"want", "to"}},
      {"gonna", {"going", "to"}},    {"gotta", {"got", "to"}},      {"dunno", {"dont", "know"}},
      {"u", {"you", ""}},            {"ur", {"your", ""}},          {"r", {"are", ""}},
      {"ppl", {"people", ""}},       {"smth", {"something", ""}},   {"sth", {"something", ""}},
      {"bout", {"about", ""}},       {"teh", {"the", ""}},
  });
  std::vector<std::string> out;
  for (const std::string& w : lint_words(line)) {
    const auto it = std::find_if(kShort.begin(), kShort.end(), [&w](const Short& s) { return s.first == w; });
    if (it == kShort.end()) {
      for (std::string& same : topic_words(w)) out.push_back(std::move(same));
      continue;
    }
    for (const std::string_view part : it->second) {
      if (!part.empty()) out.emplace_back(part);
    }
  }
  return out;
}

}  // namespace en::core
