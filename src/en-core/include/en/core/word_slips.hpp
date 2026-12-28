// The library's search words as a hurried player types them (Lore's B200): "mercant" is read as merchant, "casles" as
// castles. Names have a reading of their own (spelling.hpp), which allows more; an everyday word has far more English
// neighbours, so only what fingers do is read here. For the pick alone (unit_select.cpp), and beside the words as they
// were typed: a word read wrongly can add a line, and never takes one away.
#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::core {

class WordSlips {
 public:
  // As topic_words gives it; one of fewer than four letters, or not all of a to z, is left out.
  void add_word(std::string_view word);
  void add_as_typed(std::string_view word);  // a word of its own that is searched by nowhere: no slip of another
  void settle();  // once, after the last word and before the first question

  // The one search word that `typed` is a single slip away from: two neighbours swapped, a letter lost, doubled or hit
  // beside the right one, or a vowel for another. The first letter stands, and the last isn't lost ("boot" is no slip
  // of boots); of a word of four letters, only two swapped are read ("nwes"). Empty where there is none, or more than
  // one, a word and its own plural aside; and for a word that was added, or the plural of one. The caller asks for no
  // other that it knows.
  [[nodiscard]] std::string_view meant(std::string_view typed) const;
  [[nodiscard]] std::size_t size() const noexcept { return words_.size(); }

 private:
  std::vector<std::string> words_;     // sorted
  std::vector<std::string> as_typed_;  // sorted
};

// Whether `typed` is such a slip of `word`; both of letters a to z.
[[nodiscard]] bool one_slip(std::string_view typed, std::string_view word);

// The words of a line as topic_words gives them, but with the short forms of talk and chat written out, as the search
// words are: "Who's" is "who is" (topic_words takes it for a possessive), and so are "whos", "u" and "ppl" theirs.
[[nodiscard]] std::vector<std::string> written_out(std::string_view line);

}  // namespace en::core
