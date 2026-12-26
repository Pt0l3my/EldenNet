#pragma once
// EldenNet's own text against the game's (the design's `kb-draft --check`: MEM §5.6, NPC §4.8's PL12): does a line of
// ours have six words on end that a text of the game has too? Our files are read as plain runs of words, comments and
// all, so any text file can be asked about. A text of the game is compared in memory and goes no further: what comes
// out is where our words stand, how many on end are the same and in how many of the game's texts.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "en/dk/paths.hpp"
#include "faults.hpp"
#include "game_files.hpp"

namespace en::dk::cmd {

inline constexpr std::size_t kWordsOnEnd = 6;

// The words of a text, small letters all. An apostrophe is no letter and no gap ("isn't" is one word, whichever mark it
// has); every other mark is a gap, and so is a backslash with the letter after it.
struct TextWord {
  std::string word;
  std::uint32_t line = 1;   // the line it stands on
  std::uint32_t place = 1;  // the how manieth word of that line
};
[[nodiscard]] std::vector<TextWord> words_of(std::string_view text);

// Whether a text of the game's reads as a name or a title: one line of ten words at most, with no mark at its end that
// closes or breaks off a sentence (a closing quotation mark or bracket is looked through), and no tag there. A line
// that somebody says is often as short, and that is what the check is for: in doubt it is a line.
[[nodiscard]] bool reads_as_name(std::string_view text);

// Words of ours that a text of the game has too, as many on end as there are.
struct Stretch {
  std::uint32_t file = 0;
  std::uint32_t line = 0, place = 0;  // of the first word
  std::uint32_t words = 0;
  std::uint32_t texts = 0;            // of the game, that have at least six of them on end from the first word on
  bool whole = false;                 // it is a text of the game's from end to end
  bool name = false;                  // and every such text reads as a name
};

class OwnWords {
 public:
  void add(std::string_view text);  // the next file, the first being number 0
  [[nodiscard]] std::uint32_t files() const noexcept { return files_; }
  [[nodiscard]] std::uint64_t words() const noexcept { return words_; }

  // Compares one text of the game's, after the last of ours was added. `which` tells the game's texts apart: one that
  // comes again counts once.
  void compare(std::string_view text, std::uint64_t which);
  // By file, line and place. One that lies within another is left out.
  [[nodiscard]] std::vector<Stretch> stretches() const;

 private:
  struct Found {
    std::uint32_t words = 0;
    bool whole = false, line = false;  // a text from end to end; one that does not read as a name
    std::vector<std::uint64_t> texts;  // sorted
  };
  struct Place {
    std::uint32_t file = 0, line = 0, place = 0;
  };
  void sort_out();
  [[nodiscard]] static std::uint64_t key(const std::uint32_t* six) noexcept;

  std::uint32_t files_ = 0;
  std::uint64_t words_ = 0;
  bool sorted_out_ = false;
  std::unordered_map<std::string, std::uint32_t> numbers_;  // a word's own number, from 1
  std::vector<std::uint32_t> all_;                          // every word of ours, with 0 between two files
  std::vector<Place> places_;                               // of each
  std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> sixes_;  // where six words on end begin
  std::unordered_map<std::uint32_t, Found> found_;                       // by where it begins
};

// A file of ours, as the report names it: the folders it lies in below the one that was given, and its own name.
struct OwnFile {
  std::vector<std::string> name;
  bool read = false;
};
struct WordsCheck {
  OpenGame const* game = nullptr;
  std::vector<OwnFile> ours;
  bool cut = false;  // there were more files than are read
  std::uint64_t own_words = 0;
  std::uint64_t binders = 0, tables = 0, texts = 0, not_there = 0;  // of the game's; the last for binders
  std::optional<Fault> fault;  // the first of a binder or a table
  std::vector<Stretch> stretches;
  std::uint64_t millis = 0;
  [[nodiscard]] bool complete() const noexcept;  // every file of ours and every table of the game's was read
};

// `ours`: files, or folders, of which every text file is read (.toml, .md, .txt, .prompt, .json and code).
[[nodiscard]] WordsCheck check_words(const GameFiles& files, const std::vector<std::filesystem::path>& ours,
                                     std::string_view language = "engus");
[[nodiscard]] proto::Expected<std::string, gal::report::Problem> write_report(const WordsCheck& check);

}  // namespace en::dk::cmd
