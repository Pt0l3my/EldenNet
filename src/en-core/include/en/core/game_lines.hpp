// The game's own lines, told in the person's own words (O256; proposal 0017): what somebody would say next in the
// game's own talk stands in the prompt as matter to be told, a passage at a time, and is done with once the reply held
// it. The words are the game's, read at run time: they are kept in memory alone, while the talk is open, and stand in
// no file or log of ours. What was told is kept by the lines' numbers.
//
// - **A passage** (§4): the next lines together, for the game cuts one thought into several: four at most, 400 bytes at
//   most, the first line whole whatever its length up to 800. It ends where the script waits, which is the end of what
//   the reader gives.
// - **Told** (§5): the reply holds the passage's matter: every name in it, and a third of its other telling words or
//   more, by their stems, one at least of each line that has matter of its own; else its first lines are told, as many
//   as the reply holds the matter of. A third, for whoever tells a thing in their own words keeps its names and few of
//   its words (240 replies read, WHY§1876). It errs on the side of "not told": telling a thing twice is a small fault,
//   never telling it a large one.
// - **At rest** (§5): when a passage was given on three turns and not taken up, the telling rests until the next talk,
//   or until the game's own talk moves on: what comes after isn't told before it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::core {

inline constexpr std::size_t kPassageLines = 4;
inline constexpr std::size_t kPassageBytes = 400;
inline constexpr std::size_t kPassageFirstBytes = 800;
inline constexpr std::uint8_t kPassageTurns = 3;

// One line of the game's own talk, ahead of where it stands.
struct GameLine {
  std::uint32_t id = 0;  // the game's number for it
  std::string text;      // its words, in the player's language

  friend bool operator==(const GameLine&, const GameLine&) = default;
};

struct Passage {
  std::vector<GameLine> lines;  // their line breaks made spaces

  // Their words, a space between two: the whole passage's, or its first `n` lines'.
  [[nodiscard]] std::string text(std::size_t n = kPassageLines) const;
  friend bool operator==(const Passage&, const Passage&) = default;
};

// The next passage of `ahead` (in the script's order), the lines of `done` left out; none when nothing is left, or when
// the next line is empty or longer than a line can be.
[[nodiscard]] std::optional<Passage> next_passage(std::span<const GameLine> ahead, std::span<const std::uint32_t> done);

// Whether a reply tells `matter`, the words of a passage. Words with nothing to tell in them (no name, and fewer than
// two telling words: a greeting, a sigh) are told by any reply.
[[nodiscard]] bool tells(std::string_view reply, std::string_view matter);

// The reply's most words on a turn that has a passage (`usual` on any other): room for the passage's own and ten more,
// up to kPassageWords.
inline constexpr std::uint16_t kPassageWords = 80;
[[nodiscard]] std::uint16_t words_for(const Passage& passage, std::uint16_t usual);
// And its most sentences, where any other reply has three: two for each line of the passage and one for the Tarnished's
// own question, four at least and seven at most.
[[nodiscard]] std::uint8_t sentences_for(const Passage& passage);

// The first lines of a passage that a text tells, by their numbers, held stricter than a chat's reply is: the text is
// the passage said anew (O267), so every line with something to tell in it must have a part in it. All of them: nothing
// of the passage is missing.
[[nodiscard]] std::vector<std::uint32_t> lines_told(const Passage& passage, std::string_view text);

// What one talk has given of the game's lines.
class GameTelling {
 public:
  // The lines ahead as the reader gives them, those left out that `told` names (told in this journey before).
  void ahead(std::vector<GameLine> lines, std::span<const std::uint32_t> told = {});
  // The passage for a turn, counted as given on it; none when nothing is ahead or the telling rests.
  [[nodiscard]] std::optional<Passage> give();
  // A reply shown to its end, whose prompt held `passage`: the lines it told, by their numbers.
  std::vector<std::uint32_t> replied(const Passage& passage, std::string_view reply);

 private:
  std::vector<GameLine> ahead_;
  std::vector<std::uint32_t> done_;     // told
  std::optional<std::uint32_t> waits_;  // the first line of the passage last given
  std::uint8_t turns_ = 0;              // on how many turns it was
};

}  // namespace en::core
