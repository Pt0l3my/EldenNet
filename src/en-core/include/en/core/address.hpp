// What of a line is only said to somebody: "Friend, where is the smith?", "Thank you. And the king?", "Hey Kalé, what do
// you sell?". Nobody asks after a friend there, nor after Kalé: whoever reads a line for what it is about leaves that
// out first (Knowledge::said_to for one whose name is known).
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace en::core {

class NameSpelling;

// What somebody is called, as topic_words splits it, with and without accents.
struct CalledBy {
  std::vector<std::string> words;               // each word of their names but "the", "of" and the like
  std::vector<std::vector<std::string>> whole;  // each name whole; none that begins with "the"
};
[[nodiscard]] CalledBy called_by(std::span<const std::string> names);

// The line without its addresses and courtesies. Left out is what stands by itself between two marks, or hangs on a
// question ("Who rules here, do you know?"), and the name of the one spoken to (`who`) where it opens or ends what is
// said without a mark ("kale what do you sell"); a part of a name does so where `names` knows it as a name by itself.
// "Are you Kalé?" asks after him, "Kalé is dead" tells of him, and "Kalé's goods" are his: there the name stays. Of a
// line that is nothing else the name alone goes ("Good evening, Kalé."), and a name by itself stays.
[[nodiscard]] std::string without_address(std::string_view line, const CalledBy& who = {},
                                          const NameSpelling* names = nullptr);

}  // namespace en::core
