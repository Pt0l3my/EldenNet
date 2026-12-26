// The comparison of our own text with the game's (en/dk/own_words.hpp), over arbitrary bytes: runs of our files and of the
// game's texts, told apart by a byte 0 or 1. What it finds is held against the plain way, each word of ours beside each
// of the game's.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "en/dk/own_words.hpp"

namespace {

using Words = std::vector<en::dk::TextWord>;

// How many words are the same from these two on.
std::size_t alike(const Words& ours, std::size_t i, const Words& theirs, std::size_t j) {
  std::size_t n = 0;
  while (i + n < ours.size() && j + n < theirs.size() && ours[i + n].word == theirs[j + n].word) ++n;
  return n;
}

void need(bool holds) {
  if (!holds) std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  constexpr std::size_t kMost = 2048;
  const std::string_view all(reinterpret_cast<const char*>(data), std::min(size, kMost));
  std::vector<std::string_view> ours, theirs;
  for (std::size_t at = 0; at < all.size();) {
    const bool game = all[at] == '\1';
    const std::size_t begin = at + (all[at] == '\0' || game ? 1 : 0);
    const std::size_t end = std::min(all.find_first_of(std::string_view("\0\1", 2), begin), all.size());
    (game ? theirs : ours).push_back(all.substr(begin, end - begin));
    at = end;
  }
  en::dk::OwnWords own;
  std::vector<Words> our_words, their_words;
  for (const std::string_view t : ours) own.add(t), our_words.push_back(en::dk::words_of(t));
  for (std::size_t i = 0; i < theirs.size(); ++i) own.compare(theirs[i], i), their_words.push_back(en::dk::words_of(theirs[i]));
  const std::vector<en::dk::Stretch> found = own.stretches();
  need(own.files() == ours.size());

  // Each one told: a place of ours, the longest run from there, and in how many texts there are six of it.
  for (const en::dk::Stretch& s : found) {
    need(s.file < our_words.size() && s.words >= en::dk::kWordsOnEnd);
    const Words& w = our_words[s.file];
    const auto first = std::find_if(w.begin(), w.end(), [&](const auto& x) { return x.line == s.line && x.place == s.place; });
    need(first != w.end());
    const auto i = static_cast<std::size_t>(first - w.begin());
    std::size_t most = 0, texts = 0;
    for (const Words& t : their_words) {
      std::size_t here = 0;
      for (std::size_t j = 0; j < t.size(); ++j) here = std::max(here, alike(w, i, t, j));
      most = std::max(most, here);
      texts += here >= en::dk::kWordsOnEnd ? 1 : 0;
    }
    need(s.words == most && s.texts >= 1 && s.texts <= texts);
  }
  // And none is left out: six words on end that are alike lie within one that is told, or begin before its end.
  for (std::size_t f = 0; f < our_words.size(); ++f) {
    const Words& w = our_words[f];
    for (std::size_t i = 0; i < w.size(); ++i) {
      const bool six = std::any_of(their_words.begin(), their_words.end(), [&](const Words& t) {
        for (std::size_t j = 0; j < t.size(); ++j) {
          if (alike(w, i, t, j) >= en::dk::kWordsOnEnd) return true;
        }
        return false;
      });
      if (!six) continue;
      need(std::any_of(found.begin(), found.end(), [&](const en::dk::Stretch& s) {
        if (s.file != f) return false;
        const auto first = std::find_if(w.begin(), w.end(), [&](const auto& x) { return x.line == s.line && x.place == s.place; });
        const auto begin = static_cast<std::size_t>(first - w.begin());
        return begin <= i && i < begin + s.words;
      }));
    }
  }
  return 0;
}
