#pragma once
// Names as a hurried player types them (Lore's B87): "malania" is read as Malenia, "storm veil" as Stormveil. For the
// pick alone (unit_select.cpp): the prompt, the stored line, the memories and every check of a line's text read the
// words as they were typed. Pure, and no reading is ever a guess between two names.
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::core {

struct NameReading {
  std::string typed;  // the word as it stood in the line, or the two that together are a name
  std::string name;   // the name's word, as topic_words gives it

  friend bool operator==(const NameReading&, const NameReading&) = default;
};

// A word's letters with their accents aside ("varré" as "varre"), as the spelling compares them. It is given in small
// letters, as every word of a question is.
[[nodiscard]] std::string plain_letters(std::string_view word);
// Whether `letters` letters at the most, each added, lost, changed or swapped with the next, turn one into the other;
// both as plain_letters gives them.
[[nodiscard]] bool letters_off(std::string_view a, std::string_view b, int letters);

// The names a line may mean (knowledge/aliases.toml's `names`), and the words that are no misspelled name: those the
// library itself writes small, its search words, and the everyday words of `ordinary`.

class NameSpelling {
 public:
  void add_name(std::string_view word);
  void add_known(std::string_view word);
  void settle();  // once, after the last word and before the first reading

  struct Line {
    std::vector<std::string> words;  // the line's, each name read put in the place of what was typed
    std::vector<NameReading> read;   // none: the words are the line's own
  };
  // A word of four letters or more that is no name and no known word, and is not in `leave`, is read as the one name it
  // comes nearest to: by sound (ck and k, y and i, a letter doubled or not), or by one letter added, lost, changed or
  // swapped with the next (two where both words have eight or more). Names of four letters ask for more, those of five
  // for their first letter. Two names equally near: none. Two known words that together are a name are read as it.
  // Where half or more of the line's other words are unknown it is in another language, and nothing is read.
  [[nodiscard]] Line read(std::vector<std::string> words, std::span<const std::string> leave = {}) const;

  [[nodiscard]] bool empty() const noexcept { return names_.empty(); }
  [[nodiscard]] bool is_name(std::string_view word) const;   // a plural's ending aside
  [[nodiscard]] bool is_known(std::string_view word) const;  // a name's words too

 private:
  struct Name {
    std::string word;   // as topic_words gives it
    std::string plain;  // its accents aside
    std::string sound;
    std::uint32_t letters = 0;  // which of a to z it holds: what is far off is passed over by it
  };
  struct Near {
    int cost = 0;
    const Name* name = nullptr;
  };
  [[nodiscard]] Near nearest(std::string_view word) const;
  [[nodiscard]] const Name* joined(std::string_view a, std::string_view b) const;

  std::vector<Name> names_;          // by word
  std::vector<std::string> known_;   // sorted
};

}  // namespace en::core
