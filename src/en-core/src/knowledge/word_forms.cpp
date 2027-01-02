#include "word_forms.hpp"

#include <algorithm>
#include <utility>

namespace en::core {

std::array<std::string_view, 3> forms(std::string_view w) {
  std::array<std::string_view, 3> out = {w, w, w};
  if (w.size() > 3 && w.back() == 's') out[1] = w.substr(0, w.size() - 1);
  // "es" makes the plural of "torch", "box", "glass" and "hero" alone: "runes" aren't runs, nor "wares" wars (B232).
  if (w.size() > 4 && w.ends_with("es") && std::string_view("hosxz").find(w[w.size() - 3]) != std::string_view::npos) {
    out[2] = w.substr(0, w.size() - 2);
  }
  return out;
}

bool same_word(std::string_view a, std::string_view b) {
  for (const std::string_view x : forms(a)) {
    for (const std::string_view y : forms(b)) {
      if (x == y) return true;
    }
  }
  return false;
}

std::vector<std::string> stems(std::string_view w) {
  std::vector<std::string> out;
  const auto add = [&](std::string_view s) {
    if (std::find(out.begin(), out.end(), s) == out.end()) out.emplace_back(s);
  };
  const std::array<std::string_view, 3> own = forms(w);
  for (const std::string_view f : own) add(f);
  for (const std::string_view f : own) {
    for (const std::string_view end : {"ing", "ed", "er", "en", "y", "e"}) {
      if (f.size() < end.size() + 3 || !f.ends_with(end)) continue;
      const std::string_view s = f.substr(0, f.size() - end.size());
      add(s);
      if (s.size() > 3 && s[s.size() - 1] == s[s.size() - 2]) add(s.substr(0, s.size() - 1));
    }
  }
  return out;
}

std::vector<std::vector<std::string>> describing_words(std::span<const std::string> words) {
  static constexpr std::array<std::string_view, 114> kAny = {
      "what", "when", "where", "which", "whom", "whose", "that", "this", "these", "those", "there", "here", "them",
      "they", "their", "your", "yours", "with", "from", "about", "have", "does", "been", "were", "will", "would",
      "could", "should", "know", "tell", "think", "hear", "heard", "said", "just", "than", "then", "some", "more",
      "most", "much", "many", "such", "very", "like", "want", "ever", "even", "also", "only", "still", "into",
      "over", "please", "anything", "something", "anyone", "someone", "really", "going", "mean",
      "the", "and", "are", "you", "was", "who", "why", "how", "can", "did", "not", "for", "but", "its", "his", "her",
      "she", "him", "has", "had", "got", "get", "out", "all", "any", "one", "our", "see", "saw", "let", "say", "may",
      "yes", "sir", "now", "too", "off", "use", "way", "own", "two", "ago", "lot", "bit", "put",
      "dont", "isnt", "ive", "youre", "happen", "happens", "happened", "happening"};
  std::vector<std::vector<std::string>> out;
  for (const std::string& w : words) {
    if (w.size() < 3 || std::find(kAny.begin(), kAny.end(), w) != kAny.end()) continue;
    std::vector<std::string> s = stems(w);
    const bool again = std::any_of(out.begin(), out.end(), [&](const std::vector<std::string>& have) {
      return std::find_first_of(have.begin(), have.end(), s.begin(), s.end()) != have.end();
    });
    if (!again) out.push_back(std::move(s));
  }
  return out;
}

}  // namespace en::core
