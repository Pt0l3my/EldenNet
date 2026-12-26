#include "en/dk/own_words.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace en::dk {
namespace {

constexpr unsigned char at(std::string_view s, std::size_t i) noexcept {
  return i < s.size() ? static_cast<unsigned char>(s[i]) : 0;
}

}  // namespace

std::vector<TextWord> words_of(std::string_view s) {
  std::vector<TextWord> out;
  std::uint32_t line = 1, place = 0;
  std::string word;
  std::uint32_t word_line = 1;
  const auto end_word = [&] {
    if (word.empty()) return;
    out.push_back({std::exchange(word, {}), word_line, ++place});
  };
  const auto letter = [&](unsigned char c) {
    if (word.empty()) word_line = line;
    word.push_back(static_cast<char>(c));
  };
  for (std::size_t i = 0; i < s.size(); ++i) {
    const unsigned char c = at(s, i);
    if (c == '\n') {
      end_word();
      ++line;
      place = 0;
    } else if (c >= 'A' && c <= 'Z') {
      letter(static_cast<unsigned char>(c - 'A' + 'a'));
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      letter(c);
    } else if (c == '\'') {
      continue;
    } else if (c == '\\') {
      end_word();
      if (at(s, i + 1) != '\n') ++i;
    } else if (c < 0x80) {
      end_word();
    } else if (c == 0xe2 && at(s, i + 1) >= 0x80 && at(s, i + 1) <= 0x83) {  // general punctuation and what is by it
      const bool apostrophe = at(s, i + 1) == 0x80 && (at(s, i + 2) == 0x98 || at(s, i + 2) == 0x99);
      if (!apostrophe) end_word();
      i += 2;
    } else if (c == 0xc2 || (c == 0xe3 && at(s, i + 1) == 0x80)) {  // the marks above plain letters; wide marks
      end_word();
      i += c == 0xc2 ? 1 : 2;
    } else if (c == 0xc3) {  // the letters with accents: a capital is 0x20 below its small one
      const unsigned char d = at(s, ++i);
      letter(c);
      if (d != 0) letter(d >= 0x80 && d <= 0x9e && d != 0x97 ? static_cast<unsigned char>(d + 0x20) : d);
    } else {
      letter(c);
    }
  }
  end_word();
  return out;
}

bool reads_as_name(std::string_view s) {
  constexpr std::size_t kNameWords = 10;
  constexpr auto kClosing = std::to_array<std::string_view>(
      {" ", "\t", "\"", "'", ")", "]", "\xe2\x80\x99", "\xe2\x80\x9d", "\xc2\xbb", "\xc2\xa0"});
  constexpr auto kEnding = std::to_array<std::string_view>(
      {".", "!", "?", ",", ";", ":", "-", ">", "\xe2\x80\xa6", "\xe2\x80\x93", "\xe2\x80\x94", "\xe2\x80\x95"});
  const auto ends = [&](std::string_view with) { return s.ends_with(with); };
  while (true) {
    const auto closing = std::find_if(kClosing.begin(), kClosing.end(), ends);
    if (closing == kClosing.end()) break;
    s.remove_suffix(closing->size());
  }
  return s.find('\n') == std::string_view::npos && std::none_of(kEnding.begin(), kEnding.end(), ends) &&
         words_of(s).size() <= kNameWords;
}

void OwnWords::add(std::string_view text) {
  if (!all_.empty()) {
    all_.push_back(0);
    places_.push_back({});
  }
  for (TextWord& w : words_of(text)) {
    const auto [it, first] = numbers_.try_emplace(std::move(w.word), static_cast<std::uint32_t>(numbers_.size() + 1));
    all_.push_back(it->second);
    places_.push_back({files_, w.line, w.place});
    ++words_;
  }
  ++files_;
  sorted_out_ = false;
}

std::uint64_t OwnWords::key(const std::uint32_t* six) noexcept {
  std::uint64_t h = 0x9e3779b97f4a7c15ull;
  for (std::size_t i = 0; i < kWordsOnEnd; ++i) h = (h ^ six[i]) * 0x100000001b3ull + (h >> 29);
  return h;
}

void OwnWords::sort_out() {
  sixes_.clear();
  std::size_t on_end = 0;
  for (std::size_t i = 0; i < all_.size(); ++i) {
    on_end = all_[i] == 0 ? 0 : on_end + 1;
    if (on_end < kWordsOnEnd) continue;
    const std::size_t first = i + 1 - kWordsOnEnd;
    sixes_[key(&all_[first])].push_back(static_cast<std::uint32_t>(first));
  }
  sorted_out_ = true;
}

void OwnWords::compare(std::string_view text, std::uint64_t which) {
  if (!sorted_out_) sort_out();
  std::vector<std::uint32_t> theirs;
  for (const TextWord& w : words_of(text)) {
    const auto it = numbers_.find(w.word);
    theirs.push_back(it == numbers_.end() ? 0 : it->second);
  }
  for (std::size_t j = 0; j + kWordsOnEnd <= theirs.size(); ++j) {
    const auto met = sixes_.find(key(&theirs[j]));
    if (met == sixes_.end()) continue;
    for (const std::uint32_t p : met->second) {
      if (p > 0 && j > 0 && all_[p - 1] != 0 && all_[p - 1] == theirs[j - 1]) continue;  // told from its first word on
      std::uint32_t n = 0;
      while (p + n < all_.size() && j + n < theirs.size() && all_[p + n] != 0 && all_[p + n] == theirs[j + n]) ++n;
      if (n < kWordsOnEnd) continue;  // two sixes with one key
      Found& f = found_[p];
      if (n > f.words) f.whole = f.line = false;  // what was as long as it is no longer the longest
      if (n >= f.words && n == theirs.size()) {
        f.whole = true;
        f.line = f.line || !reads_as_name(text);
      }
      f.words = std::max(f.words, n);
      const auto at = std::lower_bound(f.texts.begin(), f.texts.end(), which);
      if (at == f.texts.end() || *at != which) f.texts.insert(at, which);
    }
  }
}

std::vector<Stretch> OwnWords::stretches() const {
  std::vector<std::uint32_t> begins;
  begins.reserve(found_.size());
  for (const auto& [p, f] : found_) begins.push_back(p);
  std::sort(begins.begin(), begins.end());
  std::vector<Stretch> out;
  std::uint64_t end = 0;
  for (const std::uint32_t p : begins) {
    const Found& f = found_.at(p);
    if (std::uint64_t{p} + f.words <= end) continue;
    end = std::uint64_t{p} + f.words;
    const Place& at = places_[p];
    out.push_back({at.file, at.line, at.place, f.words, static_cast<std::uint32_t>(f.texts.size()), f.whole,
                   f.whole && !f.line});
  }
  return out;
}

}  // namespace en::dk
