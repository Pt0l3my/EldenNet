#include "en/core/courtesy.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace en::core {

namespace {

// "I should be going", "I'll be off now", "Until we meet again": takes the first such out of the words of a line. What
// stands beside it is looked at like the rest, so "I must go to the castle" stays a matter.
bool take_leave(std::vector<std::string>& words) {
  static constexpr std::array<std::string_view, 14> kWhole = {
      "until we meet again", "until we meet", "we will meet again", "we shall meet again", "well meet again",
      "i am off", "im off", "i am leaving", "im leaving", "i am going now", "im going now", "i bid you farewell",
      "i take my leave", "i will see you"};
  static constexpr std::array<std::string_view, 14> kMust = {
      "i must", "i should", "i have to", "i need to", "i ought to", "i had better", "id better", "i had best",
      "id best", "it is time to", "its time to", "i will", "ill", "i shall"};
  constexpr std::size_t kMeans = 11;  // from here on: "I will go" may be a yes, so a bare "go" asks for a "now"
  static constexpr std::array<std::string_view, 11> kGo = {
      "be going", "be off", "be on my way", "be leaving", "get going", "take my leave", "leave you to it",
      "leave you be", "leave you", "leave", "go"};
  constexpr std::size_t kBare = 9;
  const auto at = [&](std::size_t from, std::string_view phrase) -> std::size_t {  // its words; 0 where it isn't
    std::size_t n = 0;
    while (!phrase.empty()) {
      const std::size_t end = std::min(phrase.find(' '), phrase.size());
      if (from + n >= words.size() || words[from + n] != phrase.substr(0, end)) return 0;
      phrase.remove_prefix(std::min(end + 1, phrase.size()));
      ++n;
    }
    return n;
  };
  const auto take = [&](std::size_t from, std::size_t n) {
    const auto first = words.begin() + static_cast<std::ptrdiff_t>(from);
    words.erase(first, first + static_cast<std::ptrdiff_t>(n));
    return true;
  };
  for (std::size_t i = 0; i < words.size(); ++i) {
    for (const std::string_view whole : kWhole) {
      if (const std::size_t n = at(i, whole); n != 0) return take(i, n);
    }
    for (std::size_t m = 0; m < kMust.size(); ++m) {
      std::size_t n = at(i, kMust[m]);
      if (n == 0) continue;
      bool now = false;
      for (; i + n < words.size() && (words[i + n] == "now" || words[i + n] == "really"); ++n) now = true;
      for (std::size_t g = 0; g < kGo.size(); ++g) {
        const std::size_t k = at(i + n, kGo[g]);
        if (k == 0) continue;
        now = now || (i + n + k < words.size() && words[i + n + k] == "now");
        if (g >= kBare && m >= kMeans && !now) return false;
        return take(i, n + k);
      }
    }
  }
  return false;
}

}  // namespace

bool only_courtesy(std::string_view line, std::string_view name) {
  static constexpr std::array<std::string_view, 48> kWords = {
      "hello", "hi", "hey", "greetings", "greeting", "hail", "salutations", "good", "morning", "day", "afternoon",
      "evening", "night", "well", "met", "again", "farewell", "goodbye", "bye", "until", "next", "time", "then", "now",
      "for", "later", "see", "you", "soon", "take", "care", "be", "safe", "thanks", "thank", "thee", "kindly", "very",
      "much", "so", "my", "friend", "sir", "lady", "old", "there", "to", "and"};
  static constexpr std::array<std::string_view, 15> kSays = {  // one of these must be there: "so be it then" is none
      "hello", "hi", "hey", "greetings", "hail", "salutations", "morning", "evening", "afternoon", "night", "farewell",
      "goodbye", "bye", "thanks", "thank"};
  const auto words_of = [](std::string_view s) {
    std::vector<std::string> out(1);
    for (const char c : s) {
      if ((c >= 'a' && c <= 'z') || static_cast<unsigned char>(c) >= 0x80) {
        out.back() += c;
      } else if (c >= 'A' && c <= 'Z') {
        out.back() += static_cast<char>(c - 'A' + 'a');
      } else if (!out.back().empty() && c != '\'') {
        out.emplace_back();
      }
    }
    if (out.back().empty()) out.pop_back();
    return out;
  };
  if (line.find_first_of("?0123456789") != std::string_view::npos) return false;
  std::vector<std::string> words = words_of(line);
  const std::vector<std::string> own = words_of(name);
  const bool leaves = take_leave(words);
  const auto among = [](const auto& list, const std::string& w) {
    return std::find(list.begin(), list.end(), w) != list.end();
  };
  return (leaves || !words.empty()) && words.size() <= 8 &&
         std::all_of(words.begin(), words.end(),
                     [&](const std::string& w) { return among(kWords, w) || among(own, w); }) &&
         (leaves || std::any_of(words.begin(), words.end(), [&](const std::string& w) { return among(kSays, w); }) ||
          line.find("ell met") != std::string_view::npos || line.find("ee you") != std::string_view::npos);
}

}  // namespace en::core
