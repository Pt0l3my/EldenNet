#include "en/core/said_again.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "en/core/remind.hpp"  // stems_of

namespace en::core {

namespace {

// A text's words in small letters, without marks; "I've" is one word.
std::vector<std::string> words_of(std::string_view s) {
  std::vector<std::string> out(1);
  for (std::size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (s.substr(i).starts_with("\xE2\x80\x99")) {  // the curly apostrophe
      i += 2;
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      out.back() += c;
    } else if (c >= 'A' && c <= 'Z') {
      out.back() += static_cast<char>(c - 'A' + 'a');
    } else if (static_cast<unsigned char>(c) >= 0x80 && !s.substr(i).starts_with("\xE2\x80")) {
      out.back() += c;
    } else if (c != '\'' && !out.back().empty()) {
      out.emplace_back();
    }
  }
  if (out.back().empty()) out.pop_back();
  return out;
}

bool among(std::span<const std::string_view> list, std::string_view w) {
  return std::find(list.begin(), list.end(), w) != list.end();
}

// Where a phrase stands in a list of words; the list's length where it doesn't.
std::size_t find_phrase(std::span<const std::string> words, std::span<const std::string> phrase) {
  const auto it = std::search(words.begin(), words.end(), phrase.begin(), phrase.end());
  return static_cast<std::size_t>(it - words.begin());
}

// What a line puts, without what leads in or presses.
std::vector<std::string> put(std::string_view line) {
  static constexpr auto kSmall = std::to_array<std::string_view>(
      {"a", "an", "the", "please", "so", "and", "but", "then", "well", "oh", "ah", "hey", "again", "now", "once", "just",
       "still", "really"});
  static constexpr auto kLead = std::to_array<std::string_view>(
      {"i asked you", "i asked", "i said", "i ask", "can you tell me", "could you tell me", "will you tell me",
       "do you know", "tell me", "answer me", "come on"});
  std::vector<std::string> w = words_of(line);
  std::erase_if(w, [&](const std::string& x) { return among(kSmall, x); });
  for (const std::string_view lead : kLead) {
    const std::vector<std::string> l = words_of(lead);
    if (w.size() > l.size() && std::equal(l.begin(), l.end(), w.begin())) {
      w.erase(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(l.size()));
      break;
    }
  }
  return w;
}

// Asks for the next thing, not for the same: "Tell me more about the ford", "What else do you know?" (Lore's e707).
bool asks_for_more(std::span<const std::string> line) {
  static constexpr auto kMore = std::to_array<std::string_view>(
      {"more", "else", "other", "others", "another", "new", "next", "different", "further"});
  return std::ranges::any_of(line, [](const std::string& w) { return among(kMore, w); });
}

constexpr auto kPoints = std::to_array<std::string_view>(
    {"it", "its", "that", "thats", "this", "these", "those", "there", "here", "he", "hes", "him", "his", "she", "shes",
     "her", "they", "them", "their", "one", "ones"});

// Whether a line hangs on what was said just before it, and so is about another thing each time (e707).
bool hangs_on_the_last(std::span<const std::string> line) {
  static constexpr auto kHangs = std::to_array<std::string_view>(
      {"what do you mean", "what does that mean", "how do you know", "how can you know", "are you sure", "are you certain",
       "i dont understand", "i do not understand", "i dont follow", "i dont believe you", "i do not believe you",
       "why do you say", "why do you ask", "what makes you say", "who told you", "do you think", "what do you think",
       "do you believe", "do you mean", "is that true", "what happened then", "what did you do", "what will you do",
       "what should i do", "what can i do", "what about you", "how can that be", "why would you", "would you do it"});
  static constexpr auto kTails = std::to_array<std::string_view>({"about", "of", "by", "to", "with", "for"});
  const auto bare = [](std::vector<std::string> w) {
    std::erase_if(w, [](const std::string& x) { return among(kPoints, x) || among(kTails, x) || x == "so"; });
    return w;
  };
  const std::vector<std::string> w = bare({line.begin(), line.end()});
  return std::ranges::any_of(kHangs, [&](std::string_view p) { return w == bare(put(p)); });
}

constexpr std::size_t kLeastWords = 3;      // of a line that is said to be put again
constexpr std::size_t kSentenceWords = 4;   // of a sentence, below which it is anybody's ("Take care.")
constexpr std::size_t kRunWords = 6;        // on end, for a sentence that is not the same whole
constexpr std::size_t kRefrainWords = 8;    // at most, of a sentence that may end a reply again

// The longest run of a sentence's words that stands in `said` on end.
std::size_t longest_run(std::span<const std::string> sentence, std::span<const std::string> said) {
  std::size_t best = 0;
  std::vector<std::size_t> row(said.size() + 1, 0);
  for (const std::string& w : sentence) {
    for (std::size_t j = said.size(); j > 0; --j) {
      row[j] = said[j - 1] == w ? row[j - 1] + 1 : 0;
      best = std::max(best, row[j]);
    }
  }
  return best;
}

}  // namespace

bool same_line(std::string_view a, std::string_view b, const CalledBy& who) {
  const std::vector<std::string> x = put(without_address(a, who));
  if (x.size() < kLeastWords || x != put(without_address(b, who))) return false;
  if (asks_for_more(x) || hangs_on_the_last(x)) return false;
  // "What is that?" may ask of another thing each time; with a word of its own in it, it asks the same.
  const bool points = std::ranges::any_of(x, [](const std::string& w) { return among(kPoints, w); });
  return !points || !stems_of(a).empty();
}

std::size_t answered_before(std::string_view line, std::span<const Turn> history, std::string_view name) {
  const CalledBy who = called_by(std::vector<std::string>{std::string(name)});
  std::size_t n = 0;
  bool asked = false;  // in the Tarnished's lines since the persona last spoke
  for (const Turn& t : history) {
    if (t.who == Turn::Who::Tarnished) {
      asked = asked || same_line(line, t.text, who);
    } else if (asked) {
      ++n;
      asked = false;
    }
  }
  return n;
}

bool wants_it_again(std::string_view line) {
  static constexpr auto kAsks = std::to_array<std::string_view>(
      {"what did you say", "what did you just say", "what was that", "say that again", "say it again", "say again", "repeat",
       "come again", "pardon", "beg your pardon", "didnt hear", "did not hear", "couldnt hear", "could not hear",
       "cant hear", "didnt catch", "did not catch", "one more time", "once more", "remind me", "what were you saying",
       "speak up"});
  const std::vector<std::string> w = words_of(line);
  if (w.size() == 1 && (w[0] == "what" || w[0] == "huh" || w[0] == "eh" || w[0] == "sorry")) return true;
  return std::ranges::any_of(kAsks, [&](std::string_view p) { return find_phrase(w, words_of(p)) < w.size(); });
}

bool says_again(std::string_view sentence, std::span<const Turn> earlier, std::span<const Turn> history) {
  const std::vector<std::string> w = words_of(sentence);
  if (w.size() < kSentenceWords) return false;
  const std::size_t least = std::max(std::min(w.size(), kRunWords), (w.size() * 7 + 9) / 10);
  for (const std::span<const Turn> turns : {earlier, history}) {
    for (const Turn& t : turns) {
      if (t.who == Turn::Who::Persona && longest_run(w, words_of(t.text)) >= least) return true;
    }
  }
  return false;
}

bool a_refrain(std::string_view sentence) { return words_of(sentence).size() <= kRefrainWords; }

}  // namespace en::core
