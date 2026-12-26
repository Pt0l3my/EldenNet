// What a sentence is for a voice (voices.hpp's to_say). The rules are Lore's sheet B128, from what stands in some
// 35,000 stored replies and fight lines; its pairs are the test (tests/voice/said.toml).
#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

#include "en/voice/voices.hpp"

namespace en::voice {

namespace {

struct Swap {
  std::string_view from, to;
};
constexpr Swap kSwaps[] = {
    {"\"", ""},
    {"*", ""},
    {"\xE2\x80\x9C", ""},
    {"\xE2\x80\x9D", ""},
    {"\xE2\x80\x99", "'"},
    {"\xE2\x80\x98", ""},
    {"\xE2\x80\xA6", "..."},
    {"\xE2\x80\x94", ", "},
    {"\xE2\x80\x93", ", "},
    {" - ", ", "},
    {"--", ", "},
};

char small(char c) noexcept { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
char capital(char c) noexcept { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; }
bool plain_letter(char c) noexcept { return small(c) >= 'a' && small(c) <= 'z'; }
bool letter(char c) noexcept { return plain_letter(c) || static_cast<unsigned char>(c) >= 0x80; }
bool digit(char c) noexcept { return c >= '0' && c <= '9'; }
bool one_of(char c, std::string_view marks) noexcept { return marks.find(c) != std::string_view::npos; }

// Quotation marks and asterisks go, and a dash is a pause: none before the first word, nor beside another mark.
std::string swapped(std::string_view text) {
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    const auto it = std::find_if(std::begin(kSwaps), std::end(kSwaps),
                                 [&](const Swap& s) { return text.substr(i).starts_with(s.from); });
    if (it == std::end(kSwaps)) {
      out += text[i++];
      continue;
    }
    i += it->from.size();
    if (it->to == ", ") {
      while (!out.empty() && out.back() == ' ') out.pop_back();
      if (out.empty()) continue;
      out += one_of(out.back(), ",.;:!?") ? " " : ", ";
    } else {
      out += it->to;
    }
  }
  return out;
}

// Dots as a pause are three, with a space after them, and stand between words or at the end: not before the first word
// of a sentence, nor beside another mark.
std::string dotted(std::string_view text) {
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    if (text[i] != '.' || i + 1 >= text.size() || text[i + 1] != '.') {
      out += text[i++];
      continue;
    }
    while (i < text.size() && text[i] == '.') ++i;
    std::size_t next = i;
    while (next < text.size() && text[next] == ' ') ++next;
    std::size_t end = out.size();
    while (end > 0 && out[end - 1] == ' ') --end;
    if (end == 0 || one_of(out[end - 1], ".,;:!?")) continue;
    out.resize(end);
    if (next < text.size() && one_of(text[next], ",;:!?")) {
      i = next;
    } else {
      out += "... ";
    }
  }
  return out;
}

// A growl or a click of the tongue, written without a vowel ("Grrr", "Tch"): a voice would spell it. What is said
// although it has none stays: "Hmph", "Shh", "Mmm", "Psst".
bool noise(std::string_view word) noexcept {
  if (word.size() < 3) return false;
  std::string w;
  for (const char c : word) w += small(c);
  if (!std::all_of(w.begin(), w.end(), [](char c) { return plain_letter(c) && !one_of(c, "aeiouy"); })) return false;
  return !(w.starts_with("hm") || w.starts_with("mm") || w.starts_with("sh") || w.starts_with("ps"));
}

// Word by word: a noise goes, with one mark; capitals are no letters to spell; "Hm" is written longer.
std::string worded(std::string_view text) {
  std::string out;
  const auto begins = [&out] {  // a sentence begins here
    const std::size_t end = out.find_last_not_of(' ');
    return end == std::string::npos || one_of(out[end], ".!?");
  };
  bool raise = false;  // what stood before the next word is gone, and it begins the sentence now
  for (std::size_t i = 0; i < text.size();) {
    if (!letter(text[i])) {
      out += text[i++];
      continue;
    }
    std::size_t end = i;
    while (end < text.size() &&
           (letter(text[end]) || (text[end] == '\'' && end + 1 < text.size() && letter(text[end + 1]))))
      ++end;
    std::string word(text.substr(i, end - i));
    const std::size_t before = out.find_last_not_of(' ');
    const bool alone = (begins() || out[before] == ',') && (end == text.size() || one_of(text[end], ".,;:!?")) &&
                       (i == 0 || text[i - 1] == ' ');
    if (alone && noise(word)) {
      i = end;
      if (begins()) {
        raise = true;
        while (i < text.size() && one_of(text[i], ".,;:!? ")) ++i;
      } else if (i < text.size() && text[i] == ',') {  // the comma before it stays
        ++i;
        while (i < text.size() && text[i] == ' ') ++i;
      } else {
        out.resize(before);
      }
      continue;
    }
    const bool first = begins();
    if (word.size() > 1 && std::all_of(word.begin(), word.end(), [](char c) { return c == '\'' || c != small(c); })) {
      std::transform(word.begin(), word.end(), word.begin(), small);
      if (first) word.front() = capital(word.front());
    }
    if (word == "Hm" || word == "hm") word += 'm';
    if (std::exchange(raise, false)) word.front() = capital(word.front());
    out += word;
    i = end;
  }
  return out;
}

}  // namespace

std::string to_say(std::string_view text) {
  const std::string words = worded(dotted(swapped(text)));
  std::string one;  // single spaces, none at the ends
  for (const char c : words) {
    if (c == ' ' && (one.empty() || one.back() == ' ')) continue;
    one += c;
  }
  while (!one.empty() && (one.back() == ' ' || one.back() == ',')) one.pop_back();
  if (std::none_of(one.begin(), one.end(), [](char c) { return letter(c) || digit(c); })) return {};
  return one;
}

}  // namespace en::voice
